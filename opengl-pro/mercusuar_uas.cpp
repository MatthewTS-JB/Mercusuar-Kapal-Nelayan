// ============================================================================
// PROJECT UAS KOMPUTER GRAFIK: TEMA 1 - MERCUSUAR & KAPAL NELAYAN
// File: UTS/opengl-pro/mercusuar_uas.cpp
// Disusun mengikuti pola kode praktikum (pro_6.1, pro_6.2, pro_7.2, pro_8.1, texture2)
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

const unsigned int SCR_WIDTH  = 1024;
const unsigned int SCR_HEIGHT = 720;
unsigned int curWidth  = SCR_WIDTH;
unsigned int curHeight = SCR_HEIGHT;

// --- [MATERI 2 & 3] Kamera & Proyeksi (pola pro_6.1.cpp) ---
glm::vec3 cameraPos   = glm::vec3(1.2f, 2.7f, 6.2f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp    = glm::vec3(0.0f, 1.0f, 0.0f);

bool  firstMouse   = true;
bool  cursorLocked = true;
float yaw          = -100.0f;
float pitch        = -16.0f;
float lastX        = static_cast<float>(SCR_WIDTH) / 2.0f;
float lastY        = static_cast<float>(SCR_HEIGHT) / 2.0f;
float fov          = 45.0f;
bool  isOrtho      = false;

// --- [MATERI 6] Pencahayaan Phong Mercusuar (pola pro_6.2 copy.cpp) ---
bool      lampOn      = true;
bool      spotlightOn = true;
glm::vec3 lightPos    = glm::vec3(-1.5f, 3.12f, -1.5f);
glm::vec3 lightColor  = glm::vec3(1.0f, 0.94f, 0.78f);
float     beaconAngle = 0.0f;

// --- [MATERI 7] Animasi Berbasis deltaTime (pola pro_8.1.cpp) ---
float deltaTime      = 0.0f;
float lastFrame      = 0.0f;
bool  vsyncEnabled   = true;
bool  simulateLag    = false;
float waveTimer      = 0.0f;
float shipOrbitAngle = 25.0f;

// Helper pencarian path file aset (mengambil .obj dari UAS/obj/ dan tekstur lokal UTS/opengl-pro)
bool fileExists(const std::string& path) {
    std::ifstream f(path);
    return f.good();
}

std::string resolveAsset(const std::string& relPath) {
    const std::string prefixes[] = {
        "",
        "../../UAS/",
        "../UAS/",
        "UAS/",
        "C:/Users/delae/Documents/PERSONAL/KULIAH/SEMESTERS/semester_3/Komputer Grafik/UTS/opengl-pro/",
        "C:/Users/delae/Documents/PERSONAL/KULIAH/SEMESTERS/semester_3/Komputer Grafik/UAS/"
    };
    for (const auto& p : prefixes) {
        std::string candidate = p + relPath;
        if (fileExists(candidate)) return candidate;
    }
    return relPath;
}

// ============================================================================
// [MATERI 4] STRUKTUR DATA MESH & CUSTOM OBJ LOADER (pola pro_7.2.cpp)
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
    Mesh(std::vector<Vertex> vertices, std::vector<unsigned int> indices) {
        this->vertices = vertices;
        this->indices  = indices;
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
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), &vertices[0], GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices[0], GL_STATIC_DRAW);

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
    std::istringstream viss(token);
    std::string vidStr, vtidStr, vnidStr;
    std::getline(viss, vidStr, '/');
    if (std::getline(viss, vtidStr, '/')) {
        std::getline(viss, vnidStr, '/');
    }
    if (!vidStr.empty())  vIdx  = std::stoi(vidStr);
    if (!vtidStr.empty()) vtIdx = std::stoi(vtidStr);
    if (!vnidStr.empty()) vnIdx = std::stoi(vnidStr);
}

bool loadObj(const char* path, std::vector<Vertex>& out_vert, std::vector<unsigned int>& out_ind, bool normalizeToUnit = true) {
    std::cout << "Loading Obj File : " << path << "... ";
    std::vector<glm::vec3> tmp_positions;
    std::vector<glm::vec2> tmp_texcoords;
    std::vector<glm::vec3> tmp_normals;

    out_vert.clear();
    out_ind.clear();

    std::ifstream file(path);
    if (!file.is_open()) {
        std::cout << "Error Loading Obj File : " << path << "!\n";
        return false;
    }

    std::string line;
    unsigned int vertexIdxCount = 0;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") {
            glm::vec3 pos(0.0f);
            iss >> pos.x >> pos.y >> pos.z;
            tmp_positions.push_back(pos);
        } else if (prefix == "vt") {
            glm::vec2 tex(0.0f);
            iss >> tex.x >> tex.y;
            tmp_texcoords.push_back(tex);
        } else if (prefix == "vn") {
            glm::vec3 norm(0.0f, 1.0f, 0.0f);
            iss >> norm.x >> norm.y >> norm.z;
            tmp_normals.push_back(norm);
        } else if (prefix == "f") {
            std::vector<std::string> tokens;
            std::string tok;
            while (iss >> tok) tokens.push_back(tok);
            if (tokens.size() < 3) continue;

            for (size_t i = 1; i + 1 < tokens.size(); ++i) {
                std::string tri[3] = { tokens[0], tokens[i], tokens[i + 1] };
                Vertex triVerts[3];
                bool hasNormal = true;

                for (int k = 0; k < 3; ++k) {
                    int vi, vti, vni;
                    parseFaceToken(tri[k], vi, vti, vni);

                    int pI = (vi > 0) ? vi - 1 : (vi < 0 ? static_cast<int>(tmp_positions.size()) + vi : -1);
                    int tI = (vti > 0) ? vti - 1 : (vti < 0 ? static_cast<int>(tmp_texcoords.size()) + vti : -1);
                    int nI = (vni > 0) ? vni - 1 : (vni < 0 ? static_cast<int>(tmp_normals.size()) + vni : -1);

                    triVerts[k].Position  = (pI >= 0 && pI < (int)tmp_positions.size()) ? tmp_positions[pI] : glm::vec3(0.0f);
                    triVerts[k].TexCoords = (tI >= 0 && tI < (int)tmp_texcoords.size()) ? tmp_texcoords[tI] : glm::vec2(0.0f);
                    if (nI >= 0 && nI < (int)tmp_normals.size()) {
                        triVerts[k].Normal = tmp_normals[nI];
                    } else {
                        hasNormal = false;
                    }
                }

                if (!hasNormal) {
                    glm::vec3 e1 = triVerts[1].Position - triVerts[0].Position;
                    glm::vec3 e2 = triVerts[2].Position - triVerts[0].Position;
                    glm::vec3 fn = glm::cross(e1, e2);
                    fn = (glm::length(fn) > 1e-6f) ? glm::normalize(fn) : glm::vec3(0.0f, 1.0f, 0.0f);
                    for (int k = 0; k < 3; ++k) triVerts[k].Normal = fn;
                }

                for (int k = 0; k < 3; ++k) {
                    out_vert.push_back(triVerts[k]);
                    out_ind.push_back(vertexIdxCount++);
                }
            }
        }
    }
    file.close();

    if (out_vert.empty()) return false;

    if (normalizeToUnit) {
        glm::vec3 minPt = out_vert[0].Position;
        glm::vec3 maxPt = out_vert[0].Position;
        for (const auto& v : out_vert) {
            minPt = glm::min(minPt, v.Position);
            maxPt = glm::max(maxPt, v.Position);
        }
        glm::vec3 sz = maxPt - minPt;
        float maxExtent = std::max({ sz.x, sz.y, sz.z, 1e-5f });
        glm::vec3 baseCenter((minPt.x + maxPt.x) * 0.5f, minPt.y, (minPt.z + maxPt.z) * 0.5f);
        for (auto& v : out_vert) {
            v.Position = (v.Position - baseCenter) / maxExtent;
        }
    }

    std::cout << "Model berhasil dimuat, Total Vertices: " << out_vert.size() << "\n";
    return true;
}

// ============================================================================
// [MATERI 6] SHADER GLSL (pola pro_6.2 copy.cpp + texture2.cpp)
// ============================================================================
const char* vertexShaderSource = R"(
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
        Normal = mat3(transpose(inverse(model))) * aNormal;
        TexCoord = aTexCoord;
        gl_Position = projection * view * model * vec4(aPos, 1.0);
    }
)";

const char* fragmentShaderSource = R"(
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

        // 1. Ambient
        float ambientStrength = lightOn ? 0.22 : 0.15;
        vec3 ambient = ambientStrength * vec3(0.75, 0.82, 0.95);

        vec3 diffuse  = vec3(0.0);
        vec3 specular = vec3(0.0);

        if (lightOn) {
            // 2. Diffuse
            vec3 norm = normalize(Normal);
            vec3 lightDir = normalize(lightPos - FragPos);
            float diff = max(dot(norm, lightDir), 0.0);
            diffuse = diff * lightColor;

            // 3. Specular
            vec3 viewDir = normalize(viewPos - FragPos);
            vec3 reflectDir = reflect(-lightDir, norm);
            float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
            specular = specularStrength * spec * lightColor;

            // Efek Sorot Lampu Mercusuar Berputar
            if (useSpotlight) {
                float theta       = dot(lightDir, normalize(-spotDir));
                float cutOff      = cos(radians(22.0));
                float outerCutOff = cos(radians(36.0));
                float epsilon     = cutOff - outerCutOff;
                float beam        = clamp((theta - outerCutOff) / epsilon, 0.0, 1.0);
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
// FUNGSI HELPER: SHADER, TEXTURE, GEOMETRI DASAR, & CALLBACKS
// ============================================================================
void checkCompile(unsigned int obj, bool isProgram, const char* name) {
    int ok = 0;
    char log[1024];
    if (isProgram) {
        glGetProgramiv(obj, GL_LINK_STATUS, &ok);
        if (!ok) { glGetProgramInfoLog(obj, 1024, NULL, log); std::cout << "Link error (" << name << "): " << log << "\n"; }
    } else {
        glGetShaderiv(obj, GL_COMPILE_STATUS, &ok);
        if (!ok) { glGetShaderInfoLog(obj, 1024, NULL, log); std::cout << "Compile error (" << name << "): " << log << "\n"; }
    }
}

unsigned int loadTexture(const char* path, GLint wrapMode, GLint minFilter, GLint magFilter) {
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);

    int width, height, nrChannels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path, &width, &height, &nrChannels, 0);
    if (data) {
        GLenum format = (nrChannels == 4) ? GL_RGBA : (nrChannels == 1 ? GL_RED : GL_RGB);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        std::cout << "Tekstur dimuat: " << path << " (" << width << "x" << height << ")\n";
    } else {
        std::cout << "Gagal memuat tekstur: " << path << "\n";
        unsigned char fallback[4] = { 180, 200, 220, 255 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, fallback);
    }
    stbi_image_free(data);
    return texture;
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

void drawObject(unsigned int shaderProgram, const Mesh& mesh, const glm::mat4& model,
                bool useTex, unsigned int texID, const glm::vec3& color, float specStrength = 0.4f) {
    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
    glUniform1i(glGetUniformLocation(shaderProgram, "useTexture"), useTex ? 1 : 0);
    glUniform3fv(glGetUniformLocation(shaderProgram, "objectColor"), 1, glm::value_ptr(color));
    glUniform1f(glGetUniformLocation(shaderProgram, "specularStrength"), specStrength);

    if (useTex) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texID);
    }
    mesh.Draw();
}

void updateCameraFront() {
    glm::vec3 front;
    front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    front.y = sin(glm::radians(pitch));
    front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(front);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    curWidth  = (width > 0) ? width : 1;
    curHeight = (height > 0) ? height : 1;
    glViewport(0, 0, curWidth, curHeight);
}

void mouse_callback(GLFWwindow* window, double xPosIn, double yPosIn) {
    if (!cursorLocked) return;

    float xpos = static_cast<float>(xPosIn);
    float ypos = static_cast<float>(yPosIn);

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xOffset = xpos - lastX;
    float yOffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;

    float sensitivity = 0.1f;
    yaw   += xOffset * sensitivity;
    pitch += yOffset * sensitivity;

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
        std::cout << "[Proyeksi] " << (isOrtho ? "Orthographic (Blueprint)" : "Perspective (Normal)") << "\n";
    } else if (key == GLFW_KEY_L) {
        lampOn = !lampOn;
        std::cout << "[Lighting] Lampu Mercusuar: " << (lampOn ? "NYALA" : "MATI (Ambient saja)") << "\n";
    } else if (key == GLFW_KEY_B) {
        spotlightOn = !spotlightOn;
        std::cout << "[Lighting] Mode: " << (spotlightOn ? "Spotlight Berputar" : "Point Light 360 Derajat") << "\n";
    } else if (key == GLFW_KEY_V) {
        vsyncEnabled = !vsyncEnabled;
        glfwSwapInterval(vsyncEnabled ? 1 : 0);
        std::cout << "[V-SYNC] " << (vsyncEnabled ? "On" : "Off") << "\n";
    } else if (key == GLFW_KEY_F) {
        simulateLag = !simulateLag;
        std::cout << "[Simulasi GPU Lambat] " << (simulateLag ? "Aktif (50ms)" : "Mati") << "\n";
    } else if (key == GLFW_KEY_T) {
        cursorLocked = !cursorLocked;
        firstMouse = true;
        glfwSetInputMode(window, GLFW_CURSOR, cursorLocked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    } else if (key == GLFW_KEY_R) {
        cameraPos = glm::vec3(1.2f, 2.7f, 6.2f);
        yaw       = -100.0f;
        pitch     = -16.0f;
        fov       = 45.0f;
        updateCameraFront();
        lightPos  = glm::vec3(-1.5f, 3.12f, -1.5f);
    }
}

void processInput(GLFWwindow* window) {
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

int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "UAS Tema 1 - Mercusuar & Kapal Nelayan", NULL, NULL);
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

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    updateCameraFront();
    glEnable(GL_DEPTH_TEST);

    // Object shaders
    unsigned int objVertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(objVertexShader, 1, &vertexShaderSource, NULL);
    glCompileShader(objVertexShader);
    checkCompile(objVertexShader, false, "vertex");

    unsigned int objFragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(objFragmentShader, 1, &fragmentShaderSource, NULL);
    glCompileShader(objFragmentShader);
    checkCompile(objFragmentShader, false, "fragment");

    unsigned int objShaderProgram = glCreateProgram();
    glAttachShader(objShaderProgram, objVertexShader);
    glAttachShader(objShaderProgram, objFragmentShader);
    glLinkProgram(objShaderProgram);
    checkCompile(objShaderProgram, true, "objProgram");

    // Light shaders
    unsigned int lightVertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(lightVertexShader, 1, &lightVertexShaderSource, NULL);
    glCompileShader(lightVertexShader);
    checkCompile(lightVertexShader, false, "lightVertex");

    unsigned int lightFragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(lightFragmentShader, 1, &lightFragmentShaderSource, NULL);
    glCompileShader(lightFragmentShader);
    checkCompile(lightFragmentShader, false, "lightFragment");

    unsigned int lightShaderProgram = glCreateProgram();
    glAttachShader(lightShaderProgram, lightVertexShader);
    glAttachShader(lightShaderProgram, lightFragmentShader);
    glLinkProgram(lightShaderProgram);
    checkCompile(lightShaderProgram, true, "lightProgram");

    glDeleteShader(objVertexShader);
    glDeleteShader(objFragmentShader);
    glDeleteShader(lightVertexShader);
    glDeleteShader(lightFragmentShader);

    glUseProgram(objShaderProgram);
    glUniform1i(glGetUniformLocation(objShaderProgram, "texture1"), 0);

    // Geometri dasar
    Mesh unitCube   = createCubeMesh(1.0f);
    Mesh woodCube   = createCubeMesh(2.0f);
    Mesh oceanQuad  = createQuadMesh(14.0f, 14.0f);
    Mesh sphereMesh = createSphereMesh(0.5f, 18, 24);

    // Muat 3 Model .obj Eksternal (dari UAS/obj/)
    std::vector<Vertex> verts;
    std::vector<unsigned int> inds;

    Mesh lighthouseMesh, boatMesh, signMesh;
    bool hasLighthouse = loadObj(resolveAsset("obj/mercusuar.obj").c_str(), verts, inds);
    if (hasLighthouse) lighthouseMesh = Mesh(verts, inds);

    bool hasBoat = loadObj(resolveAsset("obj/kapal_nelayan.obj").c_str(), verts, inds);
    if (hasBoat) boatMesh = Mesh(verts, inds);

    bool hasSign = loadObj(resolveAsset("obj/papan_identitas.obj").c_str(), verts, inds);
    if (hasSign) signMesh = Mesh(verts, inds);

    // Muat Tekstur (lokal UTS/opengl-pro & UAS/textures/)
    unsigned int texOcean      = loadTexture(resolveAsset("textures/air_laut.png").c_str(), GL_REPEAT, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    unsigned int texPlank      = loadTexture(resolveAsset("texture_kayu.jpg").c_str(), GL_REPEAT, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    unsigned int texBoatWood   = loadTexture(resolveAsset("natural-wood.jpg").c_str(), GL_REPEAT, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    unsigned int texLighthouse = loadTexture(resolveAsset("textures/mercusuar_dinding.png").c_str(), GL_REPEAT, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    unsigned int texIdentity   = loadTexture(resolveAsset("identitas_kelompok.png").c_str(), GL_CLAMP_TO_EDGE, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);

    std::cout << "\n===== Kontrol Tema 1: Mercusuar & Kapal Nelayan =====\n";
    std::cout << "  [W/A/S/D]    Navigasi Kamera\n";
    std::cout << "  [Mouse]      Orientasi Kamera (Pitch/Yaw Clamped)\n";
    std::cout << "  [Scroll / []] Zoom (FOV)\n";
    std::cout << "  [P]          Toggle Perspective / Orthographic\n";
    std::cout << "  [L]          Toggle Lampu Mercusuar (Nyala/Mati)\n";
    std::cout << "  [B]          Toggle Spotlight Berputar / Point Light\n";
    std::cout << "  [Panah]      Geser Posisi Lampu\n";
    std::cout << "  [V]          Toggle V-Sync\n";
    std::cout << "  [F]          Simulasi GPU Lambat (Uji Clamping)\n";
    std::cout << "  [T]          Lepas/Kunci Kursor Mouse\n";
    std::cout << "  [R]          Reset Kamera & Lampu\n";
    std::cout << "  [ESC]        Keluar\n\n";

    while (!glfwWindowShouldClose(window)) {
        float currFrame = static_cast<float>(glfwGetTime());
        deltaTime = currFrame - lastFrame;
        lastFrame = currFrame;
        if (deltaTime > 0.1f) deltaTime = 0.1f;

        if (simulateLag) std::this_thread::sleep_for(std::chrono::milliseconds(50));

        processInput(window);

        beaconAngle += 75.0f * deltaTime;
        if (beaconAngle >= 360.0f) beaconAngle -= 360.0f;

        waveTimer      += 2.8f * deltaTime;
        shipOrbitAngle += 14.0f * deltaTime;
        if (shipOrbitAngle >= 360.0f) shipOrbitAngle -= 360.0f;

        float radBeacon = glm::radians(beaconAngle);
        glm::vec3 spotDir = glm::normalize(glm::vec3(cos(radBeacon), -0.26f, sin(radBeacon)));

        glClearColor(0.03f, 0.05f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float aspect = static_cast<float>(curWidth) / static_cast<float>(curHeight);
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glm::mat4 projection;
        if (!isOrtho) {
            projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 100.0f);
        } else {
            float orthoHalfH = 4.2f * (fov / 45.0f);
            projection = glm::ortho(-orthoHalfH * aspect, orthoHalfH * aspect, -orthoHalfH, orthoHalfH, 0.1f, 100.0f);
        }

        glUseProgram(objShaderProgram);
        glUniformMatrix4fv(glGetUniformLocation(objShaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(objShaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniform3fv(glGetUniformLocation(objShaderProgram, "lightPos"), 1, glm::value_ptr(lightPos));
        glUniform3fv(glGetUniformLocation(objShaderProgram, "spotDir"), 1, glm::value_ptr(spotDir));
        glUniform3fv(glGetUniformLocation(objShaderProgram, "viewPos"), 1, glm::value_ptr(cameraPos));
        glUniform3fv(glGetUniformLocation(objShaderProgram, "lightColor"), 1, glm::value_ptr(lightColor));
        glUniform1i(glGetUniformLocation(objShaderProgram, "lightOn"), lampOn ? 1 : 0);
        glUniform1i(glGetUniformLocation(objShaderProgram, "useSpotlight"), spotlightOn ? 1 : 0);

        glm::mat4 model;

        // 1. Air Laut (Tiling GL_REPEAT UV 0..14)
        model = glm::mat4(1.0f);
        model = glm::rotate(model, glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        model = glm::scale(model, glm::vec3(20.0f, 20.0f, 1.0f));
        drawObject(objShaderProgram, oceanQuad, model, true, texOcean, glm::vec3(1.0f), 0.75f);

        // 2. Pulau & Mercusuar
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.5f, 0.10f, -1.5f));
        model = glm::scale(model, glm::vec3(3.2f, 0.25f, 3.0f));
        drawObject(objShaderProgram, unitCube, model, false, 0, glm::vec3(0.45f, 0.42f, 0.34f), 0.1f);

        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.5f, 0.28f, -1.5f));
        model = glm::scale(model, glm::vec3(2.2f, 0.18f, 2.2f));
        drawObject(objShaderProgram, unitCube, model, false, 0, glm::vec3(0.32f, 0.46f, 0.28f), 0.1f);

        if (hasLighthouse) {
            model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(-1.5f, 0.37f, -1.5f));
            model = glm::scale(model, glm::vec3(3.4f));
            drawObject(objShaderProgram, lighthouseMesh, model, true, texLighthouse, glm::vec3(1.0f), 0.45f);
        }

        // 3. Dermaga Papan Kayu
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-0.35f, 0.24f, 0.35f));
        model = glm::scale(model, glm::vec3(1.1f, 0.08f, 2.6f));
        drawObject(objShaderProgram, woodCube, model, true, texPlank, glm::vec3(1.0f), 0.25f);

        glm::vec3 pierPosts[4] = {
            {-0.82f, 0.14f, -0.55f}, {0.12f, 0.14f, -0.55f},
            {-0.82f, 0.14f,  1.45f}, {0.12f, 0.14f,  1.45f}
        };
        for (int i = 0; i < 4; ++i) {
            model = glm::mat4(1.0f);
            model = glm::translate(model, pierPosts[i]);
            model = glm::scale(model, glm::vec3(0.11f, 0.46f, 0.11f));
            drawObject(objShaderProgram, unitCube, model, true, texBoatWood, glm::vec3(1.0f), 0.2f);
        }

        // 4. Papan Identitas Kelompok
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.55f, 0.50f, -0.60f));
        model = glm::scale(model, glm::vec3(0.08f, 1.0f, 0.08f));
        drawObject(objShaderProgram, unitCube, model, true, texBoatWood, glm::vec3(1.0f), 0.2f);

        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(1.65f, 0.50f, -0.60f));
        model = glm::scale(model, glm::vec3(0.08f, 1.0f, 0.08f));
        drawObject(objShaderProgram, unitCube, model, true, texBoatWood, glm::vec3(1.0f), 0.2f);

        if (hasSign) {
            model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(1.10f, 0.92f, -0.60f));
            model = glm::scale(model, glm::vec3(1.65f));
            drawObject(objShaderProgram, signMesh, model, true, texIdentity, glm::vec3(1.0f), 0.2f);
        }

        // 5. Kapal Nelayan Kayu terombang-ambing sin(time)
        if (hasBoat) {
            float orbitRad   = glm::radians(shipOrbitAngle);
            float orbitR     = 3.4f;
            float boatX      = -0.5f + orbitR * cos(orbitRad);
            float boatZ      = -0.2f + orbitR * sin(orbitRad);
            float waveBobY   = 0.09f * std::sin(waveTimer);
            float waveRollZ  = 6.5f  * std::sin(waveTimer * 1.15f);
            float wavePitchX = 4.0f  * std::cos(waveTimer * 0.85f);

            model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(boatX, -0.04f + waveBobY, boatZ));
            model = glm::rotate(model, glm::radians(-shipOrbitAngle), glm::vec3(0.0f, 1.0f, 0.0f));
            model = glm::rotate(model, glm::radians(wavePitchX), glm::vec3(1.0f, 0.0f, 0.0f));
            model = glm::rotate(model, glm::radians(waveRollZ),  glm::vec3(0.0f, 0.0f, 1.0f));
            model = glm::scale(model, glm::vec3(1.75f));
            drawObject(objShaderProgram, boatMesh, model, true, texBoatWood, glm::vec3(1.0f), 0.45f);
        }

        // 6. Pelampung Laut Otonom
        float buoyBob = 0.07f * std::sin(waveTimer + 1.4f);
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(1.35f, 0.02f + buoyBob, 1.95f));
        model = glm::rotate(model, glm::radians(10.0f * std::sin(waveTimer)), glm::vec3(0.0f, 0.0f, 1.0f));
        model = glm::scale(model, glm::vec3(0.28f, 0.42f, 0.28f));
        drawObject(objShaderProgram, sphereMesh, model, false, 0, glm::vec3(0.95f, 0.35f, 0.15f), 0.7f);

        // 7. Visualisasi Bohlam & Sorot Lampu Mercusuar
        glUseProgram(lightShaderProgram);
        glUniformMatrix4fv(glGetUniformLocation(lightShaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(lightShaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glm::vec3 bulbColor = lampOn ? lightColor : glm::vec3(0.25f, 0.25f, 0.28f);
        glUniform3fv(glGetUniformLocation(lightShaderProgram, "bulbColor"), 1, glm::value_ptr(bulbColor));

        model = glm::mat4(1.0f);
        model = glm::translate(model, lightPos);
        model = glm::scale(model, glm::vec3(0.30f));
        glUniformMatrix4fv(glGetUniformLocation(lightShaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
        sphereMesh.Draw();

        if (lampOn && spotlightOn) {
            model = glm::mat4(1.0f);
            model = glm::translate(model, lightPos + glm::vec3(cos(radBeacon), 0.0f, sin(radBeacon)) * 0.22f);
            model = glm::scale(model, glm::vec3(0.18f));
            glUniformMatrix4fv(glGetUniformLocation(lightShaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
            sphereMesh.Draw();
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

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

    glDeleteProgram(objShaderProgram);
    glDeleteProgram(lightShaderProgram);

    glfwTerminate();
    return 0;
}
