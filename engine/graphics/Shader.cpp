#include "Shader.h"
#include <android/log.h>

#define LOG_TAG "Shader"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace RacingEngine {

Shader::Shader() : programId(0) {}

Shader::~Shader() {
    destroy();
}

void Shader::destroy() {
    if (programId != 0) {
        glDeleteProgram(programId);
        programId = 0;
    }
}

bool Shader::loadFromString(const char* vertexSource, const char* fragmentSource) {
    destroy();

    GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource);
    if (vertexShader == 0) return false;

    GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    if (fragmentShader == 0) {
        glDeleteShader(vertexShader);
        return false;
    }

    bool success = linkProgram(vertexShader, fragmentShader);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    if (!success) {
        destroy();
    }
    return success;
}

bool Shader::loadFromFile(const char* vertexPath, const char* fragmentPath) {
    (void)vertexPath;
    (void)fragmentPath;
    LOGE("loadFromFile requires external asset management - use loadFromString instead");
    return false;
}

void Shader::use() const {
    glUseProgram(programId);
}

void Shader::unuse() const {
    glUseProgram(0);
}

void Shader::setInt(const char* name, int value) const {
    if (programId == 0) return;
    GLint location = glGetUniformLocation(programId, name);
    if (location >= 0) glUniform1i(location, value);
}

void Shader::setFloat(const char* name, float value) const {
    if (programId == 0) return;
    GLint location = glGetUniformLocation(programId, name);
    if (location >= 0) glUniform1f(location, value);
}

void Shader::setVec3(const char* name, float x, float y, float z) const {
    if (programId == 0) return;
    GLint location = glGetUniformLocation(programId, name);
    if (location >= 0) glUniform3f(location, x, y, z);
}

void Shader::setVec4(const char* name, float x, float y, float z, float w) const {
    if (programId == 0) return;
    GLint location = glGetUniformLocation(programId, name);
    if (location >= 0) glUniform4f(location, x, y, z, w);
}

void Shader::setMat4(const char* name, const float* matrix) const {
    if (programId == 0) return;
    GLint location = glGetUniformLocation(programId, name);
    if (location >= 0) glUniformMatrix4fv(location, 1, GL_FALSE, matrix);
}

GLuint Shader::compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[1024];
        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
        LOGE("Shader compilation failed: %s", infoLog);
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

bool Shader::linkProgram(GLuint vertexShader, GLuint fragmentShader) {
    programId = glCreateProgram();
    glAttachShader(programId, vertexShader);
    glAttachShader(programId, fragmentShader);
    glLinkProgram(programId);

    GLint success = 0;
    glGetProgramiv(programId, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[1024];
        glGetProgramInfoLog(programId, sizeof(infoLog), nullptr, infoLog);
        LOGE("Program linking failed: %s", infoLog);
        return false;
    }

    return true;
}

} // namespace RacingEngine
