#include "TextureLoader.h"
#include <android/log.h>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#include "third_party/stb_image.h"

#define LOG_TAG "TextureLoader"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

namespace RacingEngine {

GLuint TextureLoader::createTexture(int width, int height, const unsigned char* pixels,
                                    GLenum format, bool clampToEdge) {
    if (width <= 0 || height <= 0 || !pixels) return 0;

    GLuint textureId = 0;
    glGenTextures(1, &textureId);
    glBindTexture(GL_TEXTURE_2D, textureId);

    GLint wrap = clampToEdge ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(format), width, height, 0,
                 format, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);

    glBindTexture(GL_TEXTURE_2D, 0);
    return textureId;
}

GLuint TextureLoader::loadFromData(const unsigned char* data, size_t size, bool clampToEdge) {
    if (!data || size < 8) return 0;

    int width = 0, height = 0, channels = 0;
    stbi_set_flip_vertically_on_load(0); // glTF UVs use top-left origin
    unsigned char* pixels = stbi_load_from_memory(
        data, static_cast<int>(size), &width, &height, &channels, 4);

    if (!pixels) {
        LOGE("stb_image failed to decode texture (%zu bytes): %s",
             size, stbi_failure_reason() ? stbi_failure_reason() : "unknown");
        return 0;
    }

    GLuint texId = createTexture(width, height, pixels, GL_RGBA, clampToEdge);
    stbi_image_free(pixels);
    LOGI("Decoded texture %dx%d (%d ch) -> GL id %u", width, height, channels, texId);
    return texId;
}

GLuint TextureLoader::loadFromPNG(const unsigned char* data, size_t size) {
    return loadFromData(data, size, false);
}

GLuint TextureLoader::loadFromJPEG(const unsigned char* data, size_t size) {
    return loadFromData(data, size, false);
}

GLuint TextureLoader::createSolidColor(unsigned char r, unsigned char g, unsigned char b,
                                       int width, int height) {
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    for (int i = 0; i < width * height; i++) {
        pixels[i * 4 + 0] = r;
        pixels[i * 4 + 1] = g;
        pixels[i * 4 + 2] = b;
        pixels[i * 4 + 3] = 255;
    }
    return createTexture(width, height, pixels.data(), GL_RGBA, false);
}

void TextureLoader::deleteTexture(GLuint textureId) {
    if (textureId != 0) {
        glDeleteTextures(1, &textureId);
    }
}

} // namespace RacingEngine
