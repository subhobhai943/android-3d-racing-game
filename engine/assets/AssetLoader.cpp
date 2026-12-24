#include "AssetLoader.h"
#include <android/log.h>

#define LOG_TAG "AssetLoader"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace RacingEngine {

AAssetManager* AssetLoader::assetManager = nullptr;

bool AssetLoader::initialize(AAssetManager* manager) {
    assetManager = manager;
    return assetManager != nullptr;
}

bool AssetLoader::exists(const std::string& path) {
    if (!assetManager) return false;
    AAsset* asset = AAssetManager_open(assetManager, path.c_str(), AASSET_MODE_UNKNOWN);
    if (!asset) return false;
    AAsset_close(asset);
    return true;
}

ModelData AssetLoader::loadModel(const std::string& path) {
    ModelData result;
    result.size = 0;

    if (!assetManager) {
        LOGE("AssetManager not initialized");
        return result;
    }

    AAsset* asset = AAssetManager_open(assetManager, path.c_str(), AASSET_MODE_BUFFER);
    if (!asset) {
        LOGE("Failed to open model asset: %s", path.c_str());
        return result;
    }

    off_t length = AAsset_getLength(asset);
    if (length > 0) {
        result.size = static_cast<size_t>(length);
        result.data.resize(result.size);
        int bytesRead = AAsset_read(asset, result.data.data(), result.size);
        if (bytesRead < 0 || static_cast<size_t>(bytesRead) != result.size) {
            LOGE("Incomplete read for model asset: %s", path.c_str());
            result.data.clear();
            result.size = 0;
        }
    }
    AAsset_close(asset);
    return result;
}

std::vector<unsigned char> AssetLoader::loadTexture(const std::string& path) {
    std::vector<unsigned char> data;

    if (!assetManager) {
        LOGE("AssetManager not initialized");
        return data;
    }

    AAsset* asset = AAssetManager_open(assetManager, path.c_str(), AASSET_MODE_BUFFER);
    if (!asset) {
        LOGE("Failed to open texture asset: %s", path.c_str());
        return data;
    }

    off_t length = AAsset_getLength(asset);
    if (length > 0) {
        data.resize(static_cast<size_t>(length));
        int bytesRead = AAsset_read(asset, data.data(), data.size());
        if (bytesRead < 0 || static_cast<size_t>(bytesRead) != data.size()) {
            LOGE("Incomplete read for texture asset: %s", path.c_str());
            data.clear();
        }
    }
    AAsset_close(asset);
    return data;
}

std::string AssetLoader::loadConfig() {
    auto bytes = loadTexture("asset_config.json");
    if (bytes.empty()) return {};
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

} // namespace RacingEngine
