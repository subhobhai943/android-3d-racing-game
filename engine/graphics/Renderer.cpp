#include "Renderer.h"
#include <android/log.h>
#include <cmath>
#include <cstring>

#define LOG_TAG "Renderer"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace RacingEngine {

static const char* vertexShaderSource = R"(#version 300 es
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoord;

uniform mat4 uModelMatrix;
uniform mat4 uViewMatrix;
uniform mat4 uProjectionMatrix;

out vec3 vNormal;
out vec2 vTexCoord;
out vec3 vFragPos;

void main() {
    vec4 worldPos = uModelMatrix * vec4(aPosition, 1.0);
    vFragPos = worldPos.xyz;
    vNormal = mat3(uModelMatrix) * aNormal;
    vTexCoord = aTexCoord;
    gl_Position = uProjectionMatrix * uViewMatrix * worldPos;
}
)";

static const char* fragmentShaderSource = R"(#version 300 es
precision mediump float;

in vec3 vNormal;
in vec2 vTexCoord;
in vec3 vFragPos;

uniform vec3 uLightPos;
uniform vec3 uViewPos;
uniform vec3 uObjectColor;
uniform vec3 uAmbientColor;
uniform float uAlpha;
uniform sampler2D uTexture;
uniform int uUseTexture;

out vec4 FragColor;

void main() {
    vec4 texSample = vec4(1.0);
    vec3 baseColor = uObjectColor;
    float alpha = uAlpha;

    if (uUseTexture == 1) {
        texSample = texture(uTexture, vTexCoord);
        baseColor = texSample.rgb * uObjectColor;
        alpha = texSample.a * uAlpha;
    }

    vec3 norm = normalize(vNormal);
    if (!gl_FrontFacing) {
        norm = -norm;
    }

    // Hemisphere ambient lighting (warm sky above, cool bounce below)
    float hemi = norm.y * 0.5 + 0.5;
    vec3 ambient = mix(uAmbientColor * 0.75, uAmbientColor * 1.25, hemi) * baseColor;

    // Key sun directional-like light
    vec3 lightDir = normalize(uLightPos - vFragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * vec3(1.0, 0.98, 0.92) * baseColor;

    // Subtle specular highlight
    vec3 viewDir = normalize(uViewPos - vFragPos);
    vec3 halfDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(norm, halfDir), 0.0), 32.0);
    vec3 specular = 0.25 * spec * vec3(1.0);

    vec3 lit = ambient + diffuse + specular;

    // Gentle distance fog blending toward sky horizon
    float dist = length(uViewPos - vFragPos);
    float fogFactor = clamp((dist - 160.0) / 260.0, 0.0, 1.0);
    vec3 fogColor = vec3(0.55, 0.74, 0.95);
    vec3 finalColor = mix(lit, fogColor, fogFactor);

    FragColor = vec4(finalColor, alpha);
}
)";

Renderer::Renderer()
    : lightPosition(80.0f, 160.0f, 100.0f),
      ambientR(0.45f), ambientG(0.47f), ambientB(0.52f),
      screenWidth(0), screenHeight(0) {}

Renderer::~Renderer() {
    shutdown();
}

bool Renderer::initialize() {
    LOGI("Initializing renderer...");

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    if (!loadShaders()) {
        LOGE("Failed to load shaders");
        return false;
    }

    LOGI("Renderer initialized");
    return true;
}

void Renderer::resize(int width, int height) {
    screenWidth = width;
    screenHeight = height;
    glViewport(0, 0, width, height);
    float aspect = (float)width / (float)(height > 0 ? height : 1);
    camera.setPerspective(60.0f, aspect, 0.2f, 800.0f);
}

void Renderer::beginFrame() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    shader.use();

    Matrix4 view = camera.getViewMatrix();
    Matrix4 proj = camera.getProjectionMatrix();
    shader.setMat4("uViewMatrix", view.data());
    shader.setMat4("uProjectionMatrix", proj.data());

    shader.setVec3("uLightPos", lightPosition.x, lightPosition.y, lightPosition.z);
    Vector3 camPos = camera.getPosition();
    shader.setVec3("uViewPos", camPos.x, camPos.y, camPos.z);
    shader.setVec3("uAmbientColor", ambientR, ambientG, ambientB);
    shader.setFloat("uAlpha", 1.0f);
    shader.setInt("uUseTexture", 0);
}

void Renderer::renderModel(Model& model) {
    model.draw(shader);
}

void Renderer::renderModel(Model& model, const Vector3& color) {
    model.drawWithColorOverride(shader, color);
}

void Renderer::endFrame() {
    shader.unuse();
}

void Renderer::shutdown() {
    shader.destroy();
}

void Renderer::setClearColor(float r, float g, float b, float a) {
    glClearColor(r, g, b, a);
}

bool Renderer::loadShaders() {
    return shader.loadFromString(vertexShaderSource, fragmentShaderSource);
}

Mesh* Renderer::createPlaneMesh(float width, float depth, float uvScale) {
    std::vector<Vertex> vertices(4);
    float hw = width * 0.5f;
    float hd = depth * 0.5f;

    // CCW winding when viewed from above (+Y normal)
    vertices[0] = {{-hw, 0,  hd}, {0, 1, 0}, {0, uvScale}};
    vertices[1] = {{ hw, 0,  hd}, {0, 1, 0}, {uvScale, uvScale}};
    vertices[2] = {{ hw, 0, -hd}, {0, 1, 0}, {uvScale, 0}};
    vertices[3] = {{-hw, 0, -hd}, {0, 1, 0}, {0, 0}};

    std::vector<unsigned int> indices = {0, 1, 2, 0, 2, 3};

    Mesh* mesh = new Mesh();
    mesh->upload(vertices, indices);
    return mesh;
}

Mesh* Renderer::createCubeMesh(float size) {
    float s = size * 0.5f;
    std::vector<Vertex> vertices = {
        // Front (+Z)
        {{-s, -s,  s}, {0, 0, 1}, {0, 0}},
        {{ s, -s,  s}, {0, 0, 1}, {1, 0}},
        {{ s,  s,  s}, {0, 0, 1}, {1, 1}},
        {{-s,  s,  s}, {0, 0, 1}, {0, 1}},
        // Back (-Z)
        {{ s, -s, -s}, {0, 0, -1}, {0, 0}},
        {{-s, -s, -s}, {0, 0, -1}, {1, 0}},
        {{-s,  s, -s}, {0, 0, -1}, {1, 1}},
        {{ s,  s, -s}, {0, 0, -1}, {0, 1}},
        // Top (+Y)
        {{-s,  s,  s}, {0, 1, 0}, {0, 0}},
        {{ s,  s,  s}, {0, 1, 0}, {1, 0}},
        {{ s,  s, -s}, {0, 1, 0}, {1, 1}},
        {{-s,  s, -s}, {0, 1, 0}, {0, 1}},
        // Bottom (-Y)
        {{-s, -s, -s}, {0, -1, 0}, {0, 0}},
        {{ s, -s, -s}, {0, -1, 0}, {1, 0}},
        {{ s, -s,  s}, {0, -1, 0}, {1, 1}},
        {{-s, -s,  s}, {0, -1, 0}, {0, 1}},
        // Right (+X)
        {{ s, -s,  s}, {1, 0, 0}, {0, 0}},
        {{ s, -s, -s}, {1, 0, 0}, {1, 0}},
        {{ s,  s, -s}, {1, 0, 0}, {1, 1}},
        {{ s,  s,  s}, {1, 0, 0}, {0, 1}},
        // Left (-X)
        {{-s, -s, -s}, {-1, 0, 0}, {0, 0}},
        {{-s, -s,  s}, {-1, 0, 0}, {1, 0}},
        {{-s,  s,  s}, {-1, 0, 0}, {1, 1}},
        {{-s,  s, -s}, {-1, 0, 0}, {0, 1}},
    };

    std::vector<unsigned int> indices;
    for (int face = 0; face < 6; face++) {
        unsigned int base = static_cast<unsigned int>(face * 4);
        indices.push_back(base + 0);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base + 0);
        indices.push_back(base + 2);
        indices.push_back(base + 3);
    }

    Mesh* mesh = new Mesh();
    mesh->upload(vertices, indices);
    return mesh;
}

} // namespace RacingEngine
