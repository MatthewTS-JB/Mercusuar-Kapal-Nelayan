// ============================================================================
// PROJECT UAS KOMPUTER GRAFIK: TEMA 1 - MERCUSUAR & KAPAL NELAYAN
// File tunggal: UAS/tugasAkhir.cpp
//
// Integrasi 7 Materi Wajib:
//   1. 3D Coordinate Systems & Depth Space (Model Matrix T*R*S, GL_DEPTH_TEST)
//   2. Viewing & Projection (glm::lookAt, Toggle Perspective vs Ortho, FOV Zoom)
//   3. Sistem Kamera Virtual Interaktif (WASD * deltaTime, Mouse Yaw/Pitch Clamp)
//   4. Memuat Model 3D Kompleks (mercusuar.obj, kapal_nelayan.obj, papan_identitas.obj)
//   5. Texture Mapping (Tiling air laut GL_REPEAT, papan kayu, identitas kelompok)
//   6. Dasar Pencahayaan (Phong: Ambient, Diffuse, Specular + Sorot Lampu Berputar)
//   7. Dasar Animasi Waktu (deltaTime + clamping > 0.1f + Toggle V-Sync)
// ============================================================================

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <thread>
#include <chrono>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// ============================================================================
// KONFIGURASI WINDOW & GLOBAL STATE
// ============================================================================
unsigned int g_scrWidth  = 1024;
unsigned int g_scrHeight = 720;

// --- [MATERI 2 & 3] Variabel Kamera & Proyeksi ---
glm::vec3 cameraPos   = glm::vec3(1.2f, 2.7f, 6.2f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp    = glm::vec3(0.0f, 1.0f, 0.0f);

bool  firstMouse   = true;
bool  cursorLocked = true;
float yaw          = -100.0f;
float pitch        = -16.0f;
float lastX        = static_cast<float>(g_scrWidth) / 2.0f;
float lastY        = static_cast<float>(g_scrHeight) / 2.0f;
float fov          = 45.0f;
bool  isOrtho      = false;

// --- [MATERI 6] Variabel Pencahayaan Mercusuar (Phong + Sorot Berputar) ---
bool      lampOn       = true;   // Toggle Lampu Mercusuar (tombol L)
bool      spotlightOn  = true;   // Toggle Mode Sorot Berputar vs Omnidirectional (tombol B)
glm::vec3 lightPos     = glm::vec3(-1.5f, 3.12f, -1.5f); // Puncak ruang lampu mercusuar
glm::vec3 lightColor   = glm::vec3(1.0f, 0.94f, 0.78f);  // Cahaya hangat lampu mercusuar
float     beaconAngle  = 0.0f;   // Sudut putar lampu mercusuar (derajat)

// --- [MATERI 7] Variabel Waktu & Animasi ---
float deltaTime    = 0.0f;
float lastFrame    = 0.0f;
bool  vsyncEnabled = true;
bool  simulateLag  = false;

float waveTimer      = 0.0f;  // Timer gelombang laut untuk sin(time)
float shipOrbitAngle = 25.0f; // Sudut pelayaran kapal nelayan mengitari pulau

// ============================================================================
// HELPER PATH ASET (kompatibel dijalankan dari UAS/, UAS/src/, atau UTS/opengl-pro/)
// ============================================================================
bool fileExists(const std::string& path) {
    std::ifstream f(path);
    return f.good();
}

std::string resolveAsset(const std::string& relPath) {
    const std::string prefixes[] = {
        "",
        "../",
        "../../UAS/",
        "../UAS/",
        "UAS/",
        "C:/Users/delae/Documents/PERSONAL/KULIAH/SEMESTERS/semester_3/Komputer Grafik/UAS/",
        "C:/Users/delae/Documents/PERSONAL/KULIAH/SEMESTERS/semester_3/Komputer Grafik/UTS/opengl-pro/"
    };
    for (const auto& p : prefixes) {
        std::string candidate = p + relPath;
        if (fileExists(candidate)) return candidate;
    }
    return relPath;
}

// ============================================================================
// [MATERI 4] STRUKTUR DATA MESH & CUSTOM OBJ LOADER
// ============================================================================
struct Vertex {
    glm::vec3 Position;
    glm::vec2 TexCoords;
    glm::vec3 Normal;
};

class Mesh {
public:
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    unsigned int VAO = 0;

    Mesh() = default;
    Mesh(const std::vector<Vertex>& verts, const std::vector<unsigned int>& inds)
        : vertices(verts), indices(inds) {
        setupMesh();
    }

    void Draw() const {
        if (VAO == 0 || indices.empty()) return;
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    void cleanup() {
        if (VAO) { glDeleteVertexArrays(1, &VAO); VAO = 0; }
        if (VBO) { glDeleteBuffers(1, &VBO); VBO = 0; }
        if (EBO) { glDeleteBuffers(1, &EBO); EBO = 0; }
    }

private:
    unsigned int VBO = 0, EBO = 0;

    void setupMesh() {
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);

        glBindVertexArray(VAO);

        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);

        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));

        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));

        glBindVertexArray(0);
    }
};

void parseFaceToken(const std::string& token, int& vIdx, int& vtIdx, int& vnIdx) {
    vIdx = vtIdx = vnIdx = 0;
    std::stringstream ss(token);
    std::string p1, p2, p3;
    std::getline(ss, p1, '/');
    if (std::getline(ss, p2, '/')) {
        std::getline(ss, p3, '/');
    }
    if (!p1.empty()) vIdx  = std::stoi(p1);
    if (!p2.empty()) vtIdx = std::stoi(p2);
    if (!p3.empty()) vnIdx = std::stoi(p3);
}

bool loadObj(const std::string& path, Mesh& outMesh, bool normalizeToUnit = true) {
    std::cout << "Memuat OBJ: " << path << " ... ";
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cout << "TIDAK DITEMUKAN.\n";
        return false;
    }

    std::vector<glm::vec3> tmpPos;
    std::vector<glm::vec2> tmpUV;
    std::vector<glm::vec3> tmpNorm;
    std::vector<Vertex> outVerts;
    std::vector<unsigned int> outInds;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") {
            glm::vec3 p(0.0f);
            iss >> p.x >> p.y >> p.z;
            tmpPos.push_back(p);
        } else if (prefix == "vt") {
            glm::vec2 uv(0.0f);
            iss >> uv.x >> uv.y;
            tmpUV.push_back(uv);
        } else if (prefix == "vn") {
            glm::vec3 n(0.0f, 1.0f, 0.0f);
            iss >> n.x >> n.y >> n.z;
            tmpNorm.push_back(n);
        } else if (prefix == "f") {
            std::vector<std::string> tokens;
            std::string tok;
            while (iss >> tok) tokens.push_back(tok);
            if (tokens.size() < 3) continue;

            for (size_t i = 1; i + 1 < tokens.size(); ++i) {
                std::string tri[3] = { tokens[0], tokens[i], tokens[i + 1] };
                Vertex triVerts[3];
                bool hasFileNormal = true;

                for (int k = 0; k < 3; ++k) {
                    int vi, vti, vni;
                    parseFaceToken(tri[k], vi, vti, vni);

                    auto resolveIdx = [](int idx, size_t count) -> int {
                        if (idx > 0) return idx - 1;
                        if (idx < 0) return static_cast<int>(count) + idx;
                        return -1;
                    };

                    int pI = resolveIdx(vi, tmpPos.size());
                    int tI = resolveIdx(vti, tmpUV.size());
                    int nI = resolveIdx(vni, tmpNorm.size());

                    triVerts[k].Position  = (pI >= 0 && pI < (int)tmpPos.size())  ? tmpPos[pI]  : glm::vec3(0.0f);
                    triVerts[k].TexCoords = (tI >= 0 && tI < (int)tmpUV.size())   ? tmpUV[tI]   : glm::vec2(0.0f);
                    if (nI >= 0 && nI < (int)tmpNorm.size()) {
                        triVerts[k].Normal = tmpNorm[nI];
                    } else {
                        hasFileNormal = false;
                    }
                }

                if (!hasFileNormal) {
                    glm::vec3 e1 = triVerts[1].Position - triVerts[0].Position;
                    glm::vec3 e2 = triVerts[2].Position - triVerts[0].Position;
                    glm::vec3 fn = glm::cross(e1, e2);
                    fn = (glm::length(fn) > 1e-6f) ? glm::normalize(fn) : glm::vec3(0.0f, 1.0f, 0.0f);
                    for (int k = 0; k < 3; ++k) triVerts[k].Normal = fn;
                }

                for (int k = 0; k < 3; ++k) {
                    outInds.push_back(static_cast<unsigned int>(outVerts.size()));
                    outVerts.push_back(triVerts[k]);
                }
            }
        }
    }
    file.close();

    if (outVerts.empty()) {
        std::cout << "GAGAL (0 vertices).\n";
        return false;
    }

    if (normalizeToUnit) {
        glm::vec3 minPt = outVerts[0].Position;
        glm::vec3 maxPt = outVerts[0].Position;
        for (const auto& v : outVerts) {
            minPt = glm::min(minPt, v.Position);
            maxPt = glm::max(maxPt, v.Position);
        }
        glm::vec3 size = maxPt - minPt;
        float maxExtent = std::max({ size.x, size.y, size.z, 1e-5f });
        glm::vec3 baseCenter((minPt.x + maxPt.x) * 0.5f, minPt.y, (minPt.z + maxPt.z) * 0.5f);
        for (auto& v : outVerts) {
            v.Position = (v.Position - baseCenter) / maxExtent;
        }
    }

    outMesh = Mesh(outVerts, outInds);
    std::cout << "OK (" << outVerts.size() << " vertices, " << outInds.size() / 3 << " faces)\n";
    return true;
}

// ============================================================================
// [MATERI 6] SHADER GLSL: PHONG LIGHTING + SOROT BERPUTAR MERCUSUAR
// ============================================================================
const char* sceneVertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;
    layout (location = 1) in vec2 aTexCoord;
    layout (location = 2) in vec3 aNormal;

    out vec3 FragPos;
    out vec3 Normal;
    out vec2 TexCoord;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    void main() {
        FragPos = vec3(model * vec4(aPos, 1.0));
        // Normal Matrix menjaga vektor normal tetap tegak lurus saat objek di-scale
        Normal = mat3(transpose(inverse(model))) * aNormal;
        TexCoord = aTexCoord;
        gl_Position = projection * view * vec4(FragPos, 1.0);
    }
)";

const char* sceneFragmentShaderSource = R"(
    #version 330 core
    out vec4 FragColor;

    in vec3 FragPos;
    in vec3 Normal;
    in vec2 TexCoord;

    uniform sampler2D texture1;
    uniform bool useTexture;
    uniform vec3 objectColor;

    uniform vec3 lightPos;
    uniform vec3 spotDir;
    uniform vec3 viewPos;
    uniform vec3 lightColor;
    uniform bool lightOn;
    uniform bool useSpotlight;
    uniform float specularStrength;

    void main() {
        vec3 baseColor = useTexture ? vec3(texture(texture1, TexCoord)) : objectColor;

        // 1. Ambient: cahaya malam/senja redup di sekitar pantai (tetap ada saat lampu mati)
        float ambientStrength = lightOn ? 0.22 : 0.15;
        vec3 ambient = ambientStrength * vec3(0.75, 0.82, 0.95);

        vec3 diffuse  = vec3(0.0);
        vec3 specular = vec3(0.0);

        if (lightOn) {
            vec3 norm     = normalize(Normal);
            vec3 lightDir = normalize(lightPos - FragPos);

            // 2. Diffuse
            float diff = max(dot(norm, lightDir), 0.0);
            diffuse    = diff * lightColor;

            // 3. Specular
            vec3 viewDir    = normalize(viewPos - FragPos);
            vec3 reflectDir = reflect(-lightDir, norm);
            float spec      = pow(max(dot(viewDir, reflectDir), 0.0), 32);
            specular        = specularStrength * spec * lightColor;

            // Efek Sorot Mercusuar Berputar (Spotlight Cone)
            if (useSpotlight) {
                float theta       = dot(lightDir, normalize(-spotDir));
                float cutOff      = cos(radians(22.0));
                float outerCutOff = cos(radians(36.0));
                float epsilon     = cutOff - outerCutOff;
                float beam        = clamp((theta - outerCutOff) / epsilon, 0.0, 1.0);
                // Cahaya dasar mercusuar redup + sorot utama sangat terang di arah putaran
                float intensity   = 0.20 + 1.35 * beam;
                diffuse  *= intensity;
                specular *= intensity;
            }
        }

        vec3 result = (ambient + diffuse + specular) * baseColor;
        FragColor = vec4(result, 1.0);
    }
)";

const char* lightVertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;
    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;
    void main() {
        gl_Position = projection * view * model * vec4(aPos, 1.0);
    }
)";

const char* lightFragmentShaderSource = R"(
    #version 330 core
    out vec4 FragColor;
    uniform vec3 bulbColor;
    void main() {
        FragColor = vec4(bulbColor, 1.0);
    }
)";

// ============================================================================
// HELPER SHADER, TEKSTUR, & GEOMETRI DASAR
// ============================================================================
void checkCompileErrors(unsigned int obj, bool isProgram, const std::string& label) {
    int success = 0;
    char infoLog[1024];
    if (isProgram) {
        glGetProgramiv(obj, GL_LINK_STATUS, &success);
        if (!success) {
            glGetProgramInfoLog(obj, 1024, nullptr, infoLog);
            std::cerr << "[Shader Link Error - " << label << "]\n" << infoLog << "\n";
        }
    } else {
        glGetShaderiv(obj, GL_COMPILE_STATUS, &success);
        if (!success) {
            glGetShaderInfoLog(obj, 1024, nullptr, infoLog);
            std::cerr << "[Shader Compile Error - " << label << "]\n" << infoLog << "\n";
        }
    }
}

unsigned int createShaderProgram(const char* vsSrc, const char* fsSrc, const std::string& name) {
    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vsSrc, nullptr);
    glCompileShader(vs);
    checkCompileErrors(vs, false, name + " VS");

    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fsSrc, nullptr);
    glCompileShader(fs);
    checkCompileErrors(fs, false, name + " FS");

    unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    checkCompileErrors(prog, true, name + " Program");

    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

unsigned int loadTexture(const std::string& fullPath, GLint wrapMode, GLint minFilter, GLint magFilter) {
    unsigned int textureID = 0;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);

    int width, height, nrChannels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(fullPath.c_str(), &width, &height, &nrChannels, 0);
    if (data) {
        GLenum format = GL_RGB;
        if (nrChannels == 1) format = GL_RED;
        else if (nrChannels == 4) format = GL_RGBA;

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        std::cout << "Tekstur dimuat: " << fullPath << " (" << width << "x" << height << ")\n";
    } else {
        std::cout << "PERINGATAN: Gagal memuat tekstur " << fullPath << "\n";
        unsigned char fallback[4] = { 180, 200, 220, 255 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, fallback);
    }
    stbi_image_free(data);
    return textureID;
}

Mesh createCubeMesh(float uvRepeat = 1.0f) {
    float raw[] = {
        -0.5f, -0.5f, -0.5f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f,
         0.5f,  0.5f, -0.5f, uvRepeat, uvRepeat, 0.0f, 0.0f, -1.0f,
         0.5f, -0.5f, -0.5f, uvRepeat, 0.0f, 0.0f, 0.0f, -1.0f,
         0.5f,  0.5f, -0.5f, uvRepeat, uvRepeat, 0.0f, 0.0f, -1.0f,
        -0.5f, -0.5f, -0.5f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f,
        -0.5f,  0.5f, -0.5f, 0.0f, uvRepeat, 0.0f, 0.0f, -1.0f,

        -0.5f, -0.5f,  0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
         0.5f, -0.5f,  0.5f, uvRepeat, 0.0f, 0.0f, 0.0f, 1.0f,
         0.5f,  0.5f,  0.5f, uvRepeat, uvRepeat, 0.0f, 0.0f, 1.0f,
         0.5f,  0.5f,  0.5f, uvRepeat, uvRepeat, 0.0f, 0.0f, 1.0f,
        -0.5f,  0.5f,  0.5f, 0.0f, uvRepeat, 0.0f, 0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,

        -0.5f,  0.5f,  0.5f, uvRepeat, 0.0f, -1.0f, 0.0f, 0.0f,
        -0.5f,  0.5f, -0.5f, uvRepeat, uvRepeat, -1.0f, 0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f, 0.0f, uvRepeat, -1.0f, 0.0f, 0.0f,
        -0.5f, -0.5f, -0.5f, 0.0f, uvRepeat, -1.0f, 0.0f, 0.0f,
        -0.5f, -0.5f,  0.5f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f,
        -0.5f,  0.5f,  0.5f, uvRepeat, 0.0f, -1.0f, 0.0f, 0.0f,

         0.5f,  0.5f,  0.5f, uvRepeat, 0.0f, 1.0f, 0.0f, 0.0f,
         0.5f, -0.5f, -0.5f, 0.0f, uvRepeat, 1.0f, 0.0f, 0.0f,
         0.5f,  0.5f, -0.5f, uvRepeat, uvRepeat, 1.0f, 0.0f, 0.0f,
         0.5f, -0.5f, -0.5f, 0.0f, uvRepeat, 1.0f, 0.0f, 0.0f,
         0.5f,  0.5f,  0.5f, uvRepeat, 0.0f, 1.0f, 0.0f, 0.0f,
         0.5f, -0.5f,  0.5f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,

        -0.5f, -0.5f, -0.5f, 0.0f, uvRepeat, 0.0f, -1.0f, 0.0f,
         0.5f, -0.5f, -0.5f, uvRepeat, uvRepeat, 0.0f, -1.0f, 0.0f,
         0.5f, -0.5f,  0.5f, uvRepeat, 0.0f, 0.0f, -1.0f, 0.0f,
         0.5f, -0.5f,  0.5f, uvRepeat, 0.0f, 0.0f, -1.0f, 0.0f,
        -0.5f, -0.5f,  0.5f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f,
        -0.5f, -0.5f, -0.5f, 0.0f, uvRepeat, 0.0f, -1.0f, 0.0f,

        -0.5f,  0.5f, -0.5f, 0.0f, uvRepeat, 0.0f, 1.0f, 0.0f,
         0.5f,  0.5f,  0.5f, uvRepeat, 0.0f, 0.0f, 1.0f, 0.0f,
         0.5f,  0.5f, -0.5f, uvRepeat, uvRepeat, 0.0f, 1.0f, 0.0f,
         0.5f,  0.5f,  0.5f, uvRepeat, 0.0f, 0.0f, 1.0f, 0.0f,
        -0.5f,  0.5f, -0.5f, 0.0f, uvRepeat, 0.0f, 1.0f, 0.0f,
        -0.5f,  0.5f,  0.5f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f
    };
    std::vector<Vertex> verts(36);
    std::vector<unsigned int> inds(36);
    for (int i = 0; i < 36; ++i) {
        verts[i].Position  = glm::vec3(raw[i * 8 + 0], raw[i * 8 + 1], raw[i * 8 + 2]);
        verts[i].TexCoords = glm::vec2(raw[i * 8 + 3], raw[i * 8 + 4]);
        verts[i].Normal    = glm::vec3(raw[i * 8 + 5], raw[i * 8 + 6], raw[i * 8 + 7]);
        inds[i] = i;
    }
    return Mesh(verts, inds);
}

Mesh createQuadMesh(float uvRepeatX = 1.0f, float uvRepeatY = 1.0f) {
    std::vector<Vertex> verts = {
        { {-0.5f, -0.5f, 0.0f}, {0.0f,      0.0f},      {0.0f, 0.0f, 1.0f} },
        { { 0.5f, -0.5f, 0.0f}, {uvRepeatX, 0.0f},      {0.0f, 0.0f, 1.0f} },
        { { 0.5f,  0.5f, 0.0f}, {uvRepeatX, uvRepeatY}, {0.0f, 0.0f, 1.0f} },
        { {-0.5f,  0.5f, 0.0f}, {0.0f,      uvRepeatY}, {0.0f, 0.0f, 1.0f} }
    };
    std::vector<unsigned int> inds = { 0, 1, 2, 0, 2, 3 };
    return Mesh(verts, inds);
}

Mesh createSphereMesh(float radius = 0.5f, int stacks = 18, int slices = 24) {
    std::vector<Vertex> verts;
    std::vector<unsigned int> inds;
    const float PI = 3.14159265359f;

    for (int i = 0; i <= stacks; ++i) {
        float phi = PI * (-0.5f + static_cast<float>(i) / stacks);
        for (int j = 0; j <= slices; ++j) {
            float theta = 2.0f * PI * static_cast<float>(j) / slices;
            glm::vec3 n(cos(phi) * cos(theta), sin(phi), cos(phi) * sin(theta));
            Vertex v;
            v.Position  = n * radius;
            v.Normal    = n;
            v.TexCoords = glm::vec2(static_cast<float>(j) / slices, static_cast<float>(i) / stacks);
            verts.push_back(v);
        }
    }
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            int a = i * (slices + 1) + j;
            int b = a + slices + 1;
            inds.push_back(a); inds.push_back(b); inds.push_back(a + 1);
            inds.push_back(a + 1); inds.push_back(b); inds.push_back(b + 1);
        }
    }
    return Mesh(verts, inds);
}

void drawObject(unsigned int shader, const Mesh& mesh, const glm::mat4& model,
                bool useTex, unsigned int texID, const glm::vec3& color, float specStrength = 0.4f) {
    glUniformMatrix4fv(glGetUniformLocation(shader, "model"), 1, GL_FALSE, glm::value_ptr(model));
    glUniform1i(glGetUniformLocation(shader, "useTexture"), useTex ? 1 : 0);
    glUniform3fv(glGetUniformLocation(shader, "objectColor"), 1, glm::value_ptr(color));
    glUniform1f(glGetUniformLocation(shader, "specularStrength"), specStrength);

    if (useTex) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texID);
    }
    mesh.Draw();
}

// ============================================================================
// [MATERI 2 & 3] CALLBACKS & INPUT HANDLER
// ============================================================================
void updateCameraFront() {
    glm::vec3 front;
    front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    front.y = sin(glm::radians(pitch));
    front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(front);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    g_scrWidth  = (width > 0) ? width : 1;
    g_scrHeight = (height > 0) ? height : 1;
    glViewport(0, 0, g_scrWidth, g_scrHeight);
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn) {
    if (!cursorLocked) return;

    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;

    float sensitivity = 0.1f;
    yaw   += xoffset * sensitivity;
    pitch += yoffset * sensitivity;

    if (pitch > 89.0f)  pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;

    updateCameraFront();
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    fov -= static_cast<float>(yoffset) * 2.5f;
    if (fov < 15.0f) fov = 15.0f;
    if (fov > 75.0f) fov = 75.0f;
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action != GLFW_PRESS) return;

    if (key == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(window, true);
    } else if (key == GLFW_KEY_P) {
        isOrtho = !isOrtho;
        std::cout << "[Proyeksi] Mode: " << (isOrtho ? "Orthographic (Blueprint)" : "Perspective (Normal)") << "\n";
    } else if (key == GLFW_KEY_L) {
        lampOn = !lampOn;
        std::cout << "[Lighting] Lampu Mercusuar: "
                  << (lampOn ? "NYALA (Ambient + Diffuse + Specular)" : "MATI (Hanya Ambient)") << "\n";
    } else if (key == GLFW_KEY_B) {
        spotlightOn = !spotlightOn;
        std::cout << "[Lighting] Mode Sorot: "
                  << (spotlightOn ? "Spotlight Berputar" : "Point Light 360 Derajat") << "\n";
    } else if (key == GLFW_KEY_V) {
        vsyncEnabled = !vsyncEnabled;
        glfwSwapInterval(vsyncEnabled ? 1 : 0);
        std::cout << "[V-Sync] Status: " << (vsyncEnabled ? "ON" : "OFF") << "\n";
    } else if (key == GLFW_KEY_F) {
        simulateLag = !simulateLag;
        std::cout << "[Clamping Test] Simulasi GPU Lambat: " << (simulateLag ? "AKTIF (50ms/frame)" : "MATI") << "\n";
    } else if (key == GLFW_KEY_T) {
        cursorLocked = !cursorLocked;
        firstMouse = true;
        glfwSetInputMode(window, GLFW_CURSOR, cursorLocked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        std::cout << "[Kamera] Kursor: " << (cursorLocked ? "Terkunci (Mouse Look)" : "Bebas") << "\n";
    } else if (key == GLFW_KEY_R) {
        cameraPos = glm::vec3(1.2f, 2.7f, 6.2f);
        yaw       = -100.0f;
        pitch     = -16.0f;
        fov       = 45.0f;
        updateCameraFront();
        lightPos  = glm::vec3(-1.5f, 3.12f, -1.5f);
        std::cout << "[Reset] Posisi kamera & lampu dikembalikan ke awal.\n";
    }
}

void processContinuousInput(GLFWwindow* window) {
    float cameraSpeed = 4.2f * deltaTime;
    glm::vec3 cameraRight = glm::normalize(glm::cross(cameraFront, cameraUp));

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) cameraPos += cameraSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) cameraPos -= cameraSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) cameraPos -= cameraSpeed * cameraRight;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) cameraPos += cameraSpeed * cameraRight;

    if (glfwGetKey(window, GLFW_KEY_LEFT_BRACKET) == GLFW_PRESS)  fov = std::min(75.0f, fov + 30.0f * deltaTime);
    if (glfwGetKey(window, GLFW_KEY_RIGHT_BRACKET) == GLFW_PRESS) fov = std::max(15.0f, fov - 30.0f * deltaTime);

    float lightMove = 2.5f * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)  lightPos.x -= lightMove;
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) lightPos.x += lightMove;
    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)    lightPos.z -= lightMove;
    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)  lightPos.z += lightMove;
}

// ============================================================================
// MAIN FUNCTION
// ============================================================================
int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(g_scrWidth, g_scrHeight, "UAS Tema 1 - Mercusuar & Kapal Nelayan", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Gagal inisialisasi GLAD!\n";
        return -1;
    }

    updateCameraFront();

    // [MATERI 1] Aktifkan Depth Testing
    glEnable(GL_DEPTH_TEST);

    unsigned int sceneShader = createShaderProgram(sceneVertexShaderSource, sceneFragmentShaderSource, "Scene");
    unsigned int lightShader = createShaderProgram(lightVertexShaderSource, lightFragmentShaderSource, "LightBeacon");

    glUseProgram(sceneShader);
    glUniform1i(glGetUniformLocation(sceneShader, "texture1"), 0);

    // Geometri dasar pulau, dermaga, laut, & bohlam
    Mesh unitCube   = createCubeMesh(1.0f);
    Mesh woodCube   = createCubeMesh(2.0f); // Papan kayu berulang
    Mesh oceanQuad  = createQuadMesh(14.0f, 14.0f); // UV 0..14 untuk tiling air laut
    Mesh sphereMesh = createSphereMesh(0.5f, 18, 24);

    // [MATERI 4] Muat Model .obj Eksternal (Mercusuar, Kapal Nelayan, Papan Identitas)
    Mesh lighthouseMesh, boatMesh, signMesh;
    bool hasLighthouse = loadObj(resolveAsset("obj/mercusuar.obj"), lighthouseMesh);
    bool hasBoat       = loadObj(resolveAsset("obj/kapal_nelayan.obj"), boatMesh);
    bool hasSign       = loadObj(resolveAsset("obj/papan_identitas.obj"), signMesh);

    // [MATERI 5] Muat Tekstur (Air Laut Tiling, Papan Kayu, Dinding Mercusuar, Identitas Kelompok)
    unsigned int texOcean      = loadTexture(resolveAsset("textures/air_laut.png"), GL_REPEAT, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    unsigned int texPlank      = loadTexture(resolveAsset("textures/texture_kayu.jpg"), GL_REPEAT, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    unsigned int texBoatWood   = loadTexture(resolveAsset("textures/natural-wood.jpg"), GL_REPEAT, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    unsigned int texLighthouse = loadTexture(resolveAsset("textures/mercusuar_dinding.png"), GL_REPEAT, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    unsigned int texIdentity   = loadTexture(resolveAsset("textures/identitas_kelompok.png"), GL_CLAMP_TO_EDGE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);

    std::cout << "\n==========================================================\n";
    std::cout << "    TEMA 1: MERCUSUAR & KAPAL NELAYAN - KONTROL\n";
    std::cout << "==========================================================\n";
    std::cout << "  W / A / S / D      : Gerak Kamera (deltaTime)\n";
    std::cout << "  Mouse              : Arah Pandang (Pitch/Yaw Clamped)\n";
    std::cout << "  Scroll / [ ]       : Zoom (FOV 15 - 75 derajat)\n";
    std::cout << "  P                  : Toggle Proyeksi (Perspective / Ortho)\n";
    std::cout << "  L                  : Toggle Lampu Mercusuar (Nyala / Mati)\n";
    std::cout << "  B                  : Toggle Mode Sorot vs Omnidirectional\n";
    std::cout << "  Tombol Panah       : Geser Posisi Cahaya\n";
    std::cout << "  V                  : Toggle V-Sync (On / Off)\n";
    std::cout << "  F                  : Toggle Simulasi Lag (Uji Clamping)\n";
    std::cout << "  T                  : Lepas/Kunci Kursor Mouse\n";
    std::cout << "  R                  : Reset Kamera & Lampu\n";
    std::cout << "  ESC                : Keluar\n";
    std::cout << "==========================================================\n\n";

    // ========================================================================
    // RENDER LOOP UTAMA
    // ========================================================================
    while (!glfwWindowShouldClose(window)) {
        // [MATERI 7] Hitung deltaTime + Clamping Anti-Frame Spike
        float currFrame = static_cast<float>(glfwGetTime());
        deltaTime = currFrame - lastFrame;
        lastFrame = currFrame;
        if (deltaTime > 0.1f) deltaTime = 0.1f;

        if (simulateLag) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }

        processContinuousInput(window);

        // Update Animasi Otonom berbasis deltaTime:
        // 1. Lampu mercusuar berputar konstan (75 derajat/detik)
        beaconAngle += 75.0f * deltaTime;
        if (beaconAngle >= 360.0f) beaconAngle -= 360.0f;

        // 2. Kapal nelayan terombang-ambing ombak sin(time) sambil berlayar mengitari pulau
        waveTimer      += 2.8f * deltaTime;
        shipOrbitAngle += 14.0f * deltaTime;
        if (shipOrbitAngle >= 360.0f) shipOrbitAngle -= 360.0f;

        float radBeacon = glm::radians(beaconAngle);
        glm::vec3 spotDir = glm::normalize(glm::vec3(cos(radBeacon), -0.26f, sin(radBeacon)));

        glClearColor(0.03f, 0.05f, 0.11f, 1.0f); // Langit malam pesisir
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // [MATERI 2] View & Projection Matrix
        float aspect = static_cast<float>(g_scrWidth) / static_cast<float>(g_scrHeight);
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glm::mat4 projection;
        if (!isOrtho) {
            projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 100.0f);
        } else {
            float orthoHalfH = 4.2f * (fov / 45.0f);
            projection = glm::ortho(-orthoHalfH * aspect, orthoHalfH * aspect,
                                    -orthoHalfH, orthoHalfH, 0.1f, 100.0f);
        }

        glUseProgram(sceneShader);
        glUniformMatrix4fv(glGetUniformLocation(sceneShader, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(sceneShader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3fv(glGetUniformLocation(sceneShader, "lightPos"), 1, glm::value_ptr(lightPos));
        glUniform3fv(glGetUniformLocation(sceneShader, "spotDir"), 1, glm::value_ptr(spotDir));
        glUniform3fv(glGetUniformLocation(sceneShader, "viewPos"), 1, glm::value_ptr(cameraPos));
        glUniform3fv(glGetUniformLocation(sceneShader, "lightColor"), 1, glm::value_ptr(lightColor));
        glUniform1i(glGetUniformLocation(sceneShader, "lightOn"), lampOn ? 1 : 0);
        glUniform1i(glGetUniformLocation(sceneShader, "useSpotlight"), spotlightOn ? 1 : 0);

        glm::mat4 model;

        // --------------------------------------------------------------------
        // 1. AIR LAUT (Tiling GL_REPEAT dengan UV 0..14)
        // --------------------------------------------------------------------
        model = glm::mat4(1.0f);
        model = glm::rotate(model, glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        model = glm::scale(model, glm::vec3(20.0f, 20.0f, 1.0f));
        drawObject(sceneShader, oceanQuad, model, true, texOcean, glm::vec3(1.0f), 0.75f);

        // --------------------------------------------------------------------
        // 2. PULAU BATU & MERCUSUAR (-1.5, 0, -1.5)
        // --------------------------------------------------------------------
        // Pulau bawah (pasir/batu pantai) & teras atas
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.5f, 0.10f, -1.5f));
        model = glm::scale(model, glm::vec3(3.2f, 0.25f, 3.0f));
        drawObject(sceneShader, unitCube, model, false, 0, glm::vec3(0.45f, 0.42f, 0.34f), 0.1f);

        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.5f, 0.28f, -1.5f));
        model = glm::scale(model, glm::vec3(2.2f, 0.18f, 2.2f));
        drawObject(sceneShader, unitCube, model, false, 0, glm::vec3(0.32f, 0.46f, 0.28f), 0.1f);

        // Model .obj 1: Mercusuar
        if (hasLighthouse) {
            model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(-1.5f, 0.37f, -1.5f));
            model = glm::scale(model, glm::vec3(3.4f));
            drawObject(sceneShader, lighthouseMesh, model, true, texLighthouse, glm::vec3(1.0f), 0.45f);
        }

        // --------------------------------------------------------------------
        // 3. DERMAGA PAPAN KAYU (Tekstur Papan Kayu + Tiang)
        // --------------------------------------------------------------------
        // Lantai dermaga papan kayu menjulur ke depan (+Z)
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-0.35f, 0.24f, 0.35f));
        model = glm::scale(model, glm::vec3(1.1f, 0.08f, 2.6f));
        drawObject(sceneShader, woodCube, model, true, texPlank, glm::vec3(1.0f), 0.25f);

        // 4 Tiang penyangga dermaga
        glm::vec3 pierPosts[4] = {
            {-0.82f, 0.14f, -0.55f}, {0.12f, 0.14f, -0.55f},
            {-0.82f, 0.14f,  1.45f}, {0.12f, 0.14f,  1.45f}
        };
        for (int i = 0; i < 4; ++i) {
            model = glm::mat4(1.0f);
            model = glm::translate(model, pierPosts[i]);
            model = glm::scale(model, glm::vec3(0.11f, 0.46f, 0.11f));
            drawObject(sceneShader, unitCube, model, true, texBoatWood, glm::vec3(1.0f), 0.2f);
        }

        // --------------------------------------------------------------------
        // 4. PAPAN IDENTITAS KELOMPOK (papan_identitas.obj + identitas_kelompok.png)
        // --------------------------------------------------------------------
        // Dua tiang penyangga papan di tepi dermaga kanan
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.55f, 0.50f, -0.60f));
        model = glm::scale(model, glm::vec3(0.08f, 1.0f, 0.08f));
        drawObject(sceneShader, unitCube, model, true, texBoatWood, glm::vec3(1.0f), 0.2f);

        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(1.65f, 0.50f, -0.60f));
        model = glm::scale(model, glm::vec3(0.08f, 1.0f, 0.08f));
        drawObject(sceneShader, unitCube, model, true, texBoatWood, glm::vec3(1.0f), 0.2f);

        if (hasSign) {
            model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(1.10f, 0.92f, -0.60f));
            model = glm::scale(model, glm::vec3(1.65f));
            drawObject(sceneShader, signMesh, model, true, texIdentity, glm::vec3(1.0f), 0.2f);
        }

        // --------------------------------------------------------------------
        // 5. KAPAL NELAYAN KAYU (kapal_nelayan.obj) — TEROMBANG-AMBING sin(time)
        // --------------------------------------------------------------------
        if (hasBoat) {
            float orbitRad = glm::radians(shipOrbitAngle);
            float orbitR   = 3.4f;
            float boatX    = -0.5f + orbitR * cos(orbitRad);
            float boatZ    = -0.2f + orbitR * sin(orbitRad);

            // Gerak terombang-ambing ombak berbasis sin(time)
            float waveBobY   = 0.09f * std::sin(waveTimer);
            float waveRollZ  = 6.5f  * std::sin(waveTimer * 1.15f);
            float wavePitchX = 4.0f  * std::cos(waveTimer * 0.85f);

            // Arah haluan kapal tangen terhadap lintasan lingkaran (+Z menghadap depan)
            float headingDeg = -shipOrbitAngle;

            model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(boatX, -0.04f + waveBobY, boatZ));
            model = glm::rotate(model, glm::radians(headingDeg), glm::vec3(0.0f, 1.0f, 0.0f));
            model = glm::rotate(model, glm::radians(wavePitchX), glm::vec3(1.0f, 0.0f, 0.0f));
            model = glm::rotate(model, glm::radians(waveRollZ),  glm::vec3(0.0f, 0.0f, 1.0f));
            model = glm::scale(model, glm::vec3(1.75f));
            drawObject(sceneShader, boatMesh, model, true, texBoatWood, glm::vec3(1.0f), 0.45f);
        }

        // --------------------------------------------------------------------
        // 6. PELAMPUNG LAUT OTONOM (Objek tambahan berayun sin(time) di dekat dermaga)
        // --------------------------------------------------------------------
        float buoyBob = 0.07f * std::sin(waveTimer + 1.4f);
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(1.35f, 0.02f + buoyBob, 1.95f));
        model = glm::rotate(model, glm::radians(10.0f * std::sin(waveTimer)), glm::vec3(0.0f, 0.0f, 1.0f));
        model = glm::scale(model, glm::vec3(0.28f, 0.42f, 0.28f));
        drawObject(sceneShader, sphereMesh, model, false, 0, glm::vec3(0.95f, 0.35f, 0.15f), 0.7f);

        // --------------------------------------------------------------------
        // 7. VISUALISASI LAMPU MERCUSUAR BERPUTAR (Light Shader)
        // --------------------------------------------------------------------
        glUseProgram(lightShader);
        glUniformMatrix4fv(glGetUniformLocation(lightShader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(lightShader, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glm::vec3 bulbColor = lampOn ? lightColor : glm::vec3(0.25f, 0.25f, 0.28f);
        glUniform3fv(glGetUniformLocation(lightShader, "bulbColor"), 1, glm::value_ptr(bulbColor));

        // Bohlam pusat di ruang lampu mercusuar
        model = glm::mat4(1.0f);
        model = glm::translate(model, lightPos);
        model = glm::scale(model, glm::vec3(0.30f));
        glUniformMatrix4fv(glGetUniformLocation(lightShader, "model"), 1, GL_FALSE, glm::value_ptr(model));
        sphereMesh.Draw();

        // Lensa sorot berputar menunjukkan arah sinar mercusuar
        if (lampOn && spotlightOn) {
            model = glm::mat4(1.0f);
            model = glm::translate(model, lightPos + glm::vec3(cos(radBeacon), 0.0f, sin(radBeacon)) * 0.22f);
            model = glm::scale(model, glm::vec3(0.18f));
            glUniformMatrix4fv(glGetUniformLocation(lightShader, "model"), 1, GL_FALSE, glm::value_ptr(model));
            sphereMesh.Draw();
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup memori GPU
    unitCube.cleanup();
    woodCube.cleanup();
    oceanQuad.cleanup();
    sphereMesh.cleanup();
    lighthouseMesh.cleanup();
    boatMesh.cleanup();
    signMesh.cleanup();

    glDeleteTextures(1, &texOcean);
    glDeleteTextures(1, &texPlank);
    glDeleteTextures(1, &texBoatWood);
    glDeleteTextures(1, &texLighthouse);
    glDeleteTextures(1, &texIdentity);

    glDeleteProgram(sceneShader);
    glDeleteProgram(lightShader);

    glfwTerminate();
    return 0;
}
