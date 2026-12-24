#include "glTFLoader.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <utility>

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "glTFLoader"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#else
#include <cstdio>
#define LOGI(...) do { std::printf("[glTFLoader] " __VA_ARGS__); std::printf("\n"); } while (0)
#define LOGE(...) do { std::fprintf(stderr, "[glTFLoader ERROR] " __VA_ARGS__); std::fprintf(stderr, "\n"); } while (0)
#endif

namespace RacingEngine {

namespace {

// Minimal self-contained JSON value & recursive-descent parser
struct JsonValue {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool boolVal = false;
    double numVal = 0.0;
    std::string strVal;
    std::vector<JsonValue> arrVal;
    std::map<std::string, JsonValue> objVal;

    const JsonValue* get(const std::string& key) const {
        if (type != Object) return nullptr;
        auto it = objVal.find(key);
        return (it != objVal.end()) ? &it->second : nullptr;
    }

    const JsonValue* at(size_t idx) const {
        if (type != Array || idx >= arrVal.size()) return nullptr;
        return &arrVal[idx];
    }

    double asNumber(double def = 0.0) const {
        return (type == Number) ? numVal : def;
    }

    int asInt(int def = 0) const {
        return (type == Number) ? static_cast<int>(numVal) : def;
    }

    bool asBool(bool def = false) const {
        return (type == Bool) ? boolVal : def;
    }

    const std::string& asString() const {
        static const std::string empty;
        return (type == String) ? strVal : empty;
    }
};

class JsonParser {
public:
    JsonParser(const char* data, size_t len) : s(data), n(len), p(0) {}

    bool parse(JsonValue& out) {
        skipWs();
        if (!parseValue(out, 0)) return false;
        skipWs();
        return true;
    }

private:
    const char* s;
    size_t n;
    size_t p;

    void skipWs() {
        while (p < n && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) {
            ++p;
        }
    }

    bool parseValue(JsonValue& out, int depth) {
        if (depth > 64) return false;
        skipWs();
        if (p >= n) return false;
        char c = s[p];
        if (c == '{') return parseObject(out, depth + 1);
        if (c == '[') return parseArray(out, depth + 1);
        if (c == '"') {
            out.type = JsonValue::String;
            return parseString(out.strVal);
        }
        if (c == 't' && p + 4 <= n && std::memcmp(s + p, "true", 4) == 0) {
            out.type = JsonValue::Bool;
            out.boolVal = true;
            p += 4;
            return true;
        }
        if (c == 'f' && p + 5 <= n && std::memcmp(s + p, "false", 5) == 0) {
            out.type = JsonValue::Bool;
            out.boolVal = false;
            p += 5;
            return true;
        }
        if (c == 'n' && p + 4 <= n && std::memcmp(s + p, "null", 4) == 0) {
            out.type = JsonValue::Null;
            p += 4;
            return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parseNumber(out);
        }
        return false;
    }

    bool parseObject(JsonValue& out, int depth) {
        out.type = JsonValue::Object;
        ++p; // '{'
        skipWs();
        if (p < n && s[p] == '}') {
            ++p;
            return true;
        }
        while (p < n) {
            skipWs();
            if (p >= n || s[p] != '"') return false;
            std::string key;
            if (!parseString(key)) return false;
            skipWs();
            if (p >= n || s[p] != ':') return false;
            ++p;
            JsonValue val;
            if (!parseValue(val, depth)) return false;
            out.objVal[std::move(key)] = std::move(val);
            skipWs();
            if (p >= n) return false;
            if (s[p] == ',') {
                ++p;
                continue;
            }
            if (s[p] == '}') {
                ++p;
                return true;
            }
            return false;
        }
        return false;
    }

    bool parseArray(JsonValue& out, int depth) {
        out.type = JsonValue::Array;
        ++p; // '['
        skipWs();
        if (p < n && s[p] == ']') {
            ++p;
            return true;
        }
        while (p < n) {
            JsonValue val;
            if (!parseValue(val, depth)) return false;
            out.arrVal.push_back(std::move(val));
            skipWs();
            if (p >= n) return false;
            if (s[p] == ',') {
                ++p;
                continue;
            }
            if (s[p] == ']') {
                ++p;
                return true;
            }
            return false;
        }
        return false;
    }

    bool parseString(std::string& out) {
        out.clear();
        ++p; // opening '"'
        while (p < n) {
            char c = s[p++];
            if (c == '"') return true;
            if (c == '\\') {
                if (p >= n) return false;
                char esc = s[p++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u':
                        if (p + 4 <= n) {
                            p += 4; // skip hex escape for ASCII paths
                            out.push_back('?');
                        } else {
                            return false;
                        }
                        break;
                    default:
                        out.push_back(esc);
                        break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parseNumber(JsonValue& out) {
        size_t start = p;
        if (s[p] == '-') ++p;
        while (p < n && std::isdigit(static_cast<unsigned char>(s[p]))) ++p;
        if (p < n && s[p] == '.') {
            ++p;
            while (p < n && std::isdigit(static_cast<unsigned char>(s[p]))) ++p;
        }
        if (p < n && (s[p] == 'e' || s[p] == 'E')) {
            ++p;
            if (p < n && (s[p] == '+' || s[p] == '-')) ++p;
            while (p < n && std::isdigit(static_cast<unsigned char>(s[p]))) ++p;
        }
        std::string numStr(s + start, p - start);
        char* endPtr = nullptr;
        out.type = JsonValue::Number;
        out.numVal = std::strtod(numStr.c_str(), &endPtr);
        return endPtr != numStr.c_str();
    }
};

struct AccessorView {
    const unsigned char* basePtr = nullptr;
    size_t count = 0;
    size_t stride = 0;
    int componentType = 0;
    std::string type;
    bool valid = false;
};

static size_t componentSize(int componentType) {
    switch (componentType) {
        case 5120: // BYTE
        case 5121: // UNSIGNED_BYTE
            return 1;
        case 5122: // SHORT
        case 5123: // UNSIGNED_SHORT
            return 2;
        case 5125: // UNSIGNED_INT
        case 5126: // FLOAT
            return 4;
        default:
            return 0;
    }
}

static size_t typeComponents(const std::string& type) {
    if (type == "SCALAR") return 1;
    if (type == "VEC2") return 2;
    if (type == "VEC3") return 3;
    if (type == "VEC4") return 4;
    if (type == "MAT4") return 16;
    return 0;
}

static AccessorView resolveAccessor(const JsonValue& root,
                                    const std::vector<unsigned char>& binData,
                                    int accessorIdx) {
    AccessorView view;
    const JsonValue* accessors = root.get("accessors");
    const JsonValue* bufferViews = root.get("bufferViews");
    if (!accessors || !bufferViews || accessorIdx < 0) return view;

    const JsonValue* acc = accessors->at(static_cast<size_t>(accessorIdx));
    if (!acc) return view;

    const JsonValue* bvIdxVal = acc->get("bufferView");
    const JsonValue* countVal = acc->get("count");
    const JsonValue* compVal = acc->get("componentType");
    const JsonValue* typeVal = acc->get("type");
    if (!bvIdxVal || !countVal || !compVal || !typeVal) return view;

    int bvIdx = bvIdxVal->asInt(-1);
    const JsonValue* bv = bufferViews->at(static_cast<size_t>(bvIdx));
    if (!bv) return view;

    size_t bvOffset = static_cast<size_t>(bv->get("byteOffset") ? bv->get("byteOffset")->asNumber(0) : 0);
    size_t bvLength = static_cast<size_t>(bv->get("byteLength") ? bv->get("byteLength")->asNumber(0) : 0);
    size_t bvStride = static_cast<size_t>(bv->get("byteStride") ? bv->get("byteStride")->asNumber(0) : 0);
    size_t accOffset = static_cast<size_t>(acc->get("byteOffset") ? acc->get("byteOffset")->asNumber(0) : 0);

    size_t count = static_cast<size_t>(countVal->asNumber(0));
    int compType = compVal->asInt(0);
    const std::string& typeStr = typeVal->asString();

    size_t elemSize = componentSize(compType) * typeComponents(typeStr);
    if (elemSize == 0 || count == 0) return view;

    size_t stride = (bvStride > 0) ? bvStride : elemSize;
    size_t startOffset = bvOffset + accOffset;
    if (startOffset > binData.size() || bvOffset + bvLength > binData.size()) {
        return view;
    }
    size_t needed = (count - 1) * stride + elemSize;
    if (startOffset + needed > binData.size()) {
        return view;
    }

    view.basePtr = binData.data() + startOffset;
    view.count = count;
    view.stride = stride;
    view.componentType = compType;
    view.type = typeStr;
    view.valid = true;
    return view;
}

static Matrix4 getNodeLocalMatrix(const JsonValue& node) {
    Matrix4 mat;
    if (const JsonValue* m = node.get("matrix")) {
        if (m->type == JsonValue::Array && m->arrVal.size() == 16) {
            for (int i = 0; i < 16; ++i) {
                mat.m[i] = static_cast<float>(m->arrVal[i].asNumber(0.0));
            }
            return mat;
        }
    }

    Vector3 t(0.0f, 0.0f, 0.0f);
    if (const JsonValue* tr = node.get("translation")) {
        if (tr->type == JsonValue::Array && tr->arrVal.size() == 3) {
            t = Vector3(static_cast<float>(tr->arrVal[0].asNumber(0.0)),
                        static_cast<float>(tr->arrVal[1].asNumber(0.0)),
                        static_cast<float>(tr->arrVal[2].asNumber(0.0)));
        }
    }

    Matrix4 rot;
    if (const JsonValue* r = node.get("rotation")) {
        if (r->type == JsonValue::Array && r->arrVal.size() == 4) {
            float x = static_cast<float>(r->arrVal[0].asNumber(0.0));
            float y = static_cast<float>(r->arrVal[1].asNumber(0.0));
            float z = static_cast<float>(r->arrVal[2].asNumber(0.0));
            float w = static_cast<float>(r->arrVal[3].asNumber(1.0));
            float len = std::sqrt(x * x + y * y + z * z + w * w);
            if (len > 1e-6f) {
                x /= len; y /= len; z /= len; w /= len;
            }
            float xx = x * x, yy = y * y, zz = z * z;
            float xy = x * y, xz = x * z, yz = y * z;
            float wx = w * x, wy = w * y, wz = w * z;

            rot.m[0] = 1.0f - 2.0f * (yy + zz);
            rot.m[1] = 2.0f * (xy + wz);
            rot.m[2] = 2.0f * (xz - wy);
            rot.m[4] = 2.0f * (xy - wz);
            rot.m[5] = 1.0f - 2.0f * (xx + zz);
            rot.m[6] = 2.0f * (yz + wx);
            rot.m[8] = 2.0f * (xz + wy);
            rot.m[9] = 2.0f * (yz - wx);
            rot.m[10] = 1.0f - 2.0f * (xx + yy);
        }
    }

    Vector3 sc(1.0f, 1.0f, 1.0f);
    if (const JsonValue* s = node.get("scale")) {
        if (s->type == JsonValue::Array && s->arrVal.size() == 3) {
            sc = Vector3(static_cast<float>(s->arrVal[0].asNumber(1.0)),
                         static_cast<float>(s->arrVal[1].asNumber(1.0)),
                         static_cast<float>(s->arrVal[2].asNumber(1.0)));
        }
    }

    return Matrix4::translate(t) * rot * Matrix4::scale(sc.x, sc.y, sc.z);
}

static Vector3 transformPoint(const Matrix4& mat, const float p[3]) {
    const float* m = mat.m;
    return Vector3(
        m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12],
        m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
        m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]);
}

static Vector3 transformNormal(const Matrix4& mat, const float n[3]) {
    const float* m = mat.m;
    Vector3 r(
        m[0] * n[0] + m[4] * n[1] + m[8] * n[2],
        m[1] * n[0] + m[5] * n[1] + m[9] * n[2],
        m[2] * n[0] + m[6] * n[1] + m[10] * n[2]);
    float len = r.length();
    return (len > 1e-6f) ? (r / len) : Vector3(0.0f, 1.0f, 0.0f);
}

static float linearToSrgb(float c) {
    c = std::max(0.0f, std::min(1.0f, c));
    if (c <= 0.0031308f) return c * 12.92f;
    return 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}

static bool isShadowNodeName(const std::string& name) {
    return name == "Shadow" || name == "shadow" || name == "Shadow_mesh";
}

} // namespace

glTFModel glTFLoader::parse(const unsigned char* data, size_t size) {
    glTFModel model;
    if (!data || size < 12) {
        LOGE("File too small for glTF binary");
        return model;
    }

    uint32_t magic = 0, version = 0, totalLength = 0;
    std::memcpy(&magic, data, 4);
    std::memcpy(&version, data + 4, 4);
    std::memcpy(&totalLength, data + 8, 4);

    if (magic != 0x46546C67) {
        LOGE("Not a valid glTF binary (bad magic: 0x%08x)", magic);
        return model;
    }
    if (version != 2) {
        LOGE("Unsupported glTF version: %u", version);
        return model;
    }
    if (totalLength > size) {
        LOGE("Truncated glTF binary (%u > %zu)", totalLength, size);
        return model;
    }

    size_t offset = 12;
    std::vector<unsigned char> jsonData;
    std::vector<unsigned char> binData;

    while (offset + 8 <= size) {
        uint32_t chunkLength = 0, chunkType = 0;
        std::memcpy(&chunkLength, data + offset, 4);
        std::memcpy(&chunkType, data + offset + 4, 4);
        offset += 8;

        if (offset + chunkLength > size) break;

        if (chunkType == 0x4E4F534A) { // JSON
            jsonData.assign(data + offset, data + offset + chunkLength);
        } else if (chunkType == 0x004E4942) { // BIN
            binData.assign(data + offset, data + offset + chunkLength);
        }
        offset += chunkLength;
    }

    if (jsonData.empty()) {
        LOGE("No JSON chunk found in glTF binary");
        return model;
    }

    JsonValue root;
    JsonParser parser(reinterpret_cast<const char*>(jsonData.data()), jsonData.size());
    if (!parser.parse(root) || root.type != JsonValue::Object) {
        LOGE("Failed to parse glTF JSON chunk");
        return model;
    }

    // Extract images metadata / embedded bytes
    const JsonValue* bufferViews = root.get("bufferViews");
    if (const JsonValue* images = root.get("images")) {
        if (images->type == JsonValue::Array) {
            model.images.resize(images->arrVal.size());
            for (size_t i = 0; i < images->arrVal.size(); ++i) {
                const JsonValue& img = images->arrVal[i];
                if (const JsonValue* mime = img.get("mimeType")) {
                    model.images[i].mimeType = mime->asString();
                }
                if (const JsonValue* uri = img.get("uri")) {
                    model.images[i].uri = uri->asString();
                } else if (const JsonValue* bvIdxVal = img.get("bufferView")) {
                    if (bufferViews) {
                        const JsonValue* bv = bufferViews->at(static_cast<size_t>(bvIdxVal->asInt(-1)));
                        if (bv) {
                            size_t bvOff = static_cast<size_t>(bv->get("byteOffset") ? bv->get("byteOffset")->asNumber(0) : 0);
                            size_t bvLen = static_cast<size_t>(bv->get("byteLength") ? bv->get("byteLength")->asNumber(0) : 0);
                            if (bvOff + bvLen <= binData.size() && bvLen > 0) {
                                model.images[i].bytes.assign(binData.begin() + bvOff,
                                                             binData.begin() + bvOff + bvLen);
                            }
                        }
                    }
                }
            }
        }
    }

    const JsonValue* meshes = root.get("meshes");
    const JsonValue* nodes = root.get("nodes");
    const JsonValue* materials = root.get("materials");
    const JsonValue* textures = root.get("textures");
    if (!meshes || meshes->type != JsonValue::Array) {
        LOGE("No meshes array found in glTF JSON");
        return model;
    }

    bool hasBounds = false;
    Vector3 minB(0, 0, 0), maxB(0, 0, 0);

    auto appendMesh = [&](int meshIdx, const Matrix4& worldMat, const std::string& nodeName) {
        if (isShadowNodeName(nodeName)) return;
        const JsonValue* mesh = meshes->at(static_cast<size_t>(meshIdx));
        if (!mesh) return;
        const JsonValue* prims = mesh->get("primitives");
        if (!prims || prims->type != JsonValue::Array) return;

        for (const JsonValue& primVal : prims->arrVal) {
            // Only support triangle mode (default 4)
            int mode = primVal.get("mode") ? primVal.get("mode")->asInt(4) : 4;
            if (mode != 4) continue;

            const JsonValue* attrs = primVal.get("attributes");
            if (!attrs) continue;
            const JsonValue* posIdxVal = attrs->get("POSITION");
            if (!posIdxVal) continue;

            AccessorView posView = resolveAccessor(root, binData, posIdxVal->asInt(-1));
            if (!posView.valid || posView.componentType != 5126 || posView.type != "VEC3") continue;

            AccessorView normView;
            if (const JsonValue* normIdxVal = attrs->get("NORMAL")) {
                normView = resolveAccessor(root, binData, normIdxVal->asInt(-1));
            }

            AccessorView texView;
            if (const JsonValue* texIdxVal = attrs->get("TEXCOORD_0")) {
                texView = resolveAccessor(root, binData, texIdxVal->asInt(-1));
            }

            glTFMeshPrimitive primitive;
            primitive.nodeName = nodeName;
            primitive.vertices.resize(posView.count);

            for (size_t v = 0; v < posView.count; ++v) {
                float rawPos[3] = {0, 0, 0};
                std::memcpy(rawPos, posView.basePtr + v * posView.stride, 12);
                Vector3 wp = transformPoint(worldMat, rawPos);
                primitive.vertices[v].position[0] = wp.x;
                primitive.vertices[v].position[1] = wp.y;
                primitive.vertices[v].position[2] = wp.z;

                if (!hasBounds) {
                    minB = wp;
                    maxB = wp;
                    hasBounds = true;
                } else {
                    minB.x = std::min(minB.x, wp.x);
                    minB.y = std::min(minB.y, wp.y);
                    minB.z = std::min(minB.z, wp.z);
                    maxB.x = std::max(maxB.x, wp.x);
                    maxB.y = std::max(maxB.y, wp.y);
                    maxB.z = std::max(maxB.z, wp.z);
                }

                if (normView.valid && v < normView.count &&
                    normView.componentType == 5126 && normView.type == "VEC3") {
                    float rawNorm[3] = {0, 1, 0};
                    std::memcpy(rawNorm, normView.basePtr + v * normView.stride, 12);
                    Vector3 wn = transformNormal(worldMat, rawNorm);
                    primitive.vertices[v].normal[0] = wn.x;
                    primitive.vertices[v].normal[1] = wn.y;
                    primitive.vertices[v].normal[2] = wn.z;
                } else {
                    primitive.vertices[v].normal[0] = 0.0f;
                    primitive.vertices[v].normal[1] = 1.0f;
                    primitive.vertices[v].normal[2] = 0.0f;
                }

                if (texView.valid && v < texView.count &&
                    texView.componentType == 5126 && texView.type == "VEC2") {
                    std::memcpy(primitive.vertices[v].texCoord,
                                texView.basePtr + v * texView.stride, 8);
                } else {
                    primitive.vertices[v].texCoord[0] = 0.0f;
                    primitive.vertices[v].texCoord[1] = 0.0f;
                }
            }

            if (const JsonValue* idxVal = primVal.get("indices")) {
                AccessorView idxView = resolveAccessor(root, binData, idxVal->asInt(-1));
                if (!idxView.valid || idxView.type != "SCALAR") continue;

                primitive.indices.reserve(idxView.count);
                for (size_t i = 0; i < idxView.count; ++i) {
                    const unsigned char* ptr = idxView.basePtr + i * idxView.stride;
                    unsigned int index = 0;
                    if (idxView.componentType == 5123) {
                        uint16_t v16 = 0;
                        std::memcpy(&v16, ptr, 2);
                        index = v16;
                    } else if (idxView.componentType == 5125) {
                        uint32_t v32 = 0;
                        std::memcpy(&v32, ptr, 4);
                        index = v32;
                    } else if (idxView.componentType == 5121) {
                        index = *ptr;
                    } else {
                        continue;
                    }
                    if (index < primitive.vertices.size()) {
                        primitive.indices.push_back(index);
                    }
                }
            } else {
                primitive.indices.resize(primitive.vertices.size());
                for (size_t i = 0; i < primitive.vertices.size(); ++i) {
                    primitive.indices[i] = static_cast<unsigned int>(i);
                }
            }

            if (primitive.indices.size() < 3) continue;

            // Compute flat normals if missing
            if (!normView.valid) {
                for (size_t i = 0; i + 2 < primitive.indices.size(); i += 3) {
                    auto& a = primitive.vertices[primitive.indices[i]];
                    auto& b = primitive.vertices[primitive.indices[i + 1]];
                    auto& c = primitive.vertices[primitive.indices[i + 2]];
                    Vector3 ab(b.position[0] - a.position[0],
                               b.position[1] - a.position[1],
                               b.position[2] - a.position[2]);
                    Vector3 ac(c.position[0] - a.position[0],
                               c.position[1] - a.position[1],
                               c.position[2] - a.position[2]);
                    Vector3 fn = Vector3::cross(ab, ac).normalized();
                    for (int k = 0; k < 3; ++k) {
                        auto& vtx = primitive.vertices[primitive.indices[i + k]];
                        vtx.normal[0] = fn.x;
                        vtx.normal[1] = fn.y;
                        vtx.normal[2] = fn.z;
                    }
                }
            }

            // Read material PBR properties
            if (materials) {
                if (const JsonValue* matIdxVal = primVal.get("material")) {
                    const JsonValue* mat = materials->at(static_cast<size_t>(matIdxVal->asInt(-1)));
                    if (mat) {
                        if (const JsonValue* ds = mat->get("doubleSided")) {
                            primitive.doubleSided = ds->asBool(false);
                        }
                        if (const JsonValue* am = mat->get("alphaMode")) {
                            primitive.alphaBlend = (am->asString() == "BLEND");
                        }
                        if (const JsonValue* pbr = mat->get("pbrMetallicRoughness")) {
                            if (const JsonValue* bcf = pbr->get("baseColorFactor")) {
                                if (bcf->type == JsonValue::Array && bcf->arrVal.size() >= 3) {
                                    primitive.baseColor[0] = linearToSrgb(static_cast<float>(bcf->arrVal[0].asNumber(1.0)));
                                    primitive.baseColor[1] = linearToSrgb(static_cast<float>(bcf->arrVal[1].asNumber(1.0)));
                                    primitive.baseColor[2] = linearToSrgb(static_cast<float>(bcf->arrVal[2].asNumber(1.0)));
                                    primitive.baseColor[3] = (bcf->arrVal.size() >= 4)
                                        ? static_cast<float>(bcf->arrVal[3].asNumber(1.0))
                                        : 1.0f;
                                }
                            }
                            if (const JsonValue* bct = pbr->get("baseColorTexture")) {
                                if (textures) {
                                    const JsonValue* texIdx = bct->get("index");
                                    if (texIdx) {
                                        const JsonValue* texObj = textures->at(static_cast<size_t>(texIdx->asInt(-1)));
                                        if (texObj) {
                                            if (const JsonValue* src = texObj->get("source")) {
                                                int imgIdx = src->asInt(-1);
                                                if (imgIdx >= 0 && static_cast<size_t>(imgIdx) < model.images.size()) {
                                                    primitive.baseColorImageIndex = imgIdx;
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            model.primitives.push_back(std::move(primitive));
        }
    };

    // Traverse scene graph with hierarchy transforms
    if (nodes && nodes->type == JsonValue::Array && !nodes->arrVal.empty()) {
        std::function<void(int, const Matrix4&)> visitNode = [&](int nodeIdx, const Matrix4& parentMat) {
            const JsonValue* node = nodes->at(static_cast<size_t>(nodeIdx));
            if (!node) return;
            std::string nodeName = node->get("name") ? node->get("name")->asString() : "";
            Matrix4 worldMat = parentMat * getNodeLocalMatrix(*node);

            if (const JsonValue* meshIdxVal = node->get("mesh")) {
                appendMesh(meshIdxVal->asInt(-1), worldMat, nodeName);
            }
            if (const JsonValue* children = node->get("children")) {
                if (children->type == JsonValue::Array) {
                    for (const JsonValue& ch : children->arrVal) {
                        visitNode(ch.asInt(-1), worldMat);
                    }
                }
            }
        };

        std::vector<int> rootNodes;
        const JsonValue* scenes = root.get("scenes");
        int sceneIdx = root.get("scene") ? root.get("scene")->asInt(0) : 0;
        if (scenes && scenes->type == JsonValue::Array && static_cast<size_t>(sceneIdx) < scenes->arrVal.size()) {
            if (const JsonValue* sceneNodes = scenes->arrVal[sceneIdx].get("nodes")) {
                if (sceneNodes->type == JsonValue::Array) {
                    for (const JsonValue& rn : sceneNodes->arrVal) {
                        rootNodes.push_back(rn.asInt(-1));
                    }
                }
            }
        }

        if (!rootNodes.empty()) {
            Matrix4 identity;
            for (int rn : rootNodes) {
                visitNode(rn, identity);
            }
        } else {
            // Fallback: find nodes with no parent
            std::vector<bool> isChild(nodes->arrVal.size(), false);
            for (const JsonValue& node : nodes->arrVal) {
                if (const JsonValue* children = node.get("children")) {
                    for (const JsonValue& ch : children->arrVal) {
                        int idx = ch.asInt(-1);
                        if (idx >= 0 && static_cast<size_t>(idx) < isChild.size()) {
                            isChild[idx] = true;
                        }
                    }
                }
            }
            Matrix4 identity;
            for (size_t i = 0; i < nodes->arrVal.size(); ++i) {
                if (!isChild[i]) visitNode(static_cast<int>(i), identity);
            }
        }
    } else {
        Matrix4 identity;
        for (size_t i = 0; i < meshes->arrVal.size(); ++i) {
            appendMesh(static_cast<int>(i), identity, "");
        }
    }

    model.minBounds = minB;
    model.maxBounds = maxB;
    model.valid = !model.primitives.empty();

    LOGI("glTF parsed: %zu primitives, %zu images, valid=%d, bounds=(%.2f,%.2f,%.2f)-(%.2f,%.2f,%.2f)",
         model.primitives.size(), model.images.size(), model.valid ? 1 : 0,
         minB.x, minB.y, minB.z, maxB.x, maxB.y, maxB.z);
    return model;
}

} // namespace RacingEngine
