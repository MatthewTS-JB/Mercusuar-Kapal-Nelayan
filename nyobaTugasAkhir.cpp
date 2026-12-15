#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <map>
#include <tuple>
#include <unordered_map>
#include <cmath>
#include <cstdio>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// Anggota 1 State kamera, proyeksi, input mouse 
unsigned int SCR_WIDTH  = 1000;
unsigned int SCR_HEIGHT = 650;

glm::vec3 cameraPos   = glm::vec3(0.0f, 1.6f, 2.4f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp    = glm::vec3(0.0f, 1.0f, 0.0f);

float yaw = -90.0f, pitch = -14.0f;
float lastX = 500.0f, lastY = 325.0f;
bool  firstMouse   = true;
bool  mouseCaptured = true;

// Proyeksi
bool  useOrtho  = false;     // P
float fov       = 60.0f;     // derajat (zoom perspective), batas 20..90
float orthoSize = 4.2f;      // setengah tinggi frustum ortho (zoom ortho)

// Simpan kamera perspective saat berpindah ke ortho agar bisa dipulihkan
struct CamState { glm::vec3 pos; float yaw, pitch, fov; };
CamState savedCam;

// Hitung ulang cameraFront dari yaw & pitch (koordinat bola -> kartesius)
void updateCameraFront() {
    glm::vec3 f;
    f.x = std::cos(glm::radians(yaw)) * std::cos(glm::radians(pitch));
    f.y = std::sin(glm::radians(pitch));
    f.z = std::sin(glm::radians(yaw)) * std::cos(glm::radians(pitch));
    cameraFront = glm::normalize(f);
}

// Arahkan kamera dari 'pos' ke 'target' (dipakai untuk preset isometrik)
void setCameraLookAt(const glm::vec3& pos, const glm::vec3& target) {
    cameraPos = pos;
    glm::vec3 f = glm::normalize(target - pos);
    yaw   = glm::degrees(std::atan2(f.z, f.x));
    pitch = glm::degrees(std::asin(f.y));
    updateCameraFront();
}

// Toggle Perspective <-> Orthographic
void toggleProjection() {
    if (!useOrtho) {
        savedCam = { cameraPos, yaw, pitch, fov };
        setCameraLookAt(glm::vec3(6.0f, 6.0f, 6.0f), glm::vec3(0.0f, 1.0f, 0.0f)); // sudut isometrik
        useOrtho = true;
    } else {
        cameraPos = savedCam.pos; yaw = savedCam.yaw; pitch = savedCam.pitch; fov = savedCam.fov;
        updateCameraFront();
        useOrtho = false;
    }
    firstMouse = true;
}

// Anggota 3 State pencahayaan & animasi 
bool  lampOn     = true;     // L lampu meja
bool  ceilingOn  = true;     // O lampu plafon
int   lightMode  = 1;        // 1 penuh, 2 ambient, 3 diffuse, 4 specular
bool  vsyncOn    = true;     // V
bool  paused     = false;    // Spasi
bool  titleDirty = true;

// Lampu meja bisa digeser di atas meja (sumber cahaya ikut bergerak)
const glm::vec3 LAMP_HOME(0.58f, 0.75f, -2.62f);
glm::vec3 lampPos = LAMP_HOME;

const char* modeName() {
    switch (lightMode) {
        case 2:  return "Ambient saja";
        case 3:  return "Diffuse saja";
        case 4:  return "Specular saja";
        default: return "Phong penuh";
    }
}

//  Anggota 3, 3 Shader GLSL - Phong lighting model
const char* vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;
    layout (location = 1) in vec2 aTexCoord;
    layout (location = 2) in vec3 aNormal;

    out vec3 FragPos;     // posisi fragment di WORLD space
    out vec3 Normal;      // normal di WORLD space
    out vec2 TexCoord;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;
    uniform mat3 normalMatrix;   // transpose(inverse(mat3(model)))
    uniform vec2 uvScale;        // pengali UV -> tiling [Anggota 2 | Materi 5]

    void main()
    {
        FragPos  = vec3(model * vec4(aPos, 1.0));
        Normal   = normalMatrix * aNormal;
        TexCoord = aTexCoord * uvScale;
        // [TEORI] urutan transformasi: clip = Projection * View * Model * posisi lokal
        gl_Position = projection * view * vec4(FragPos, 1.0);
    }
)";

const char* fragmentShaderSource = R"(
    #version 330 core
    #define NUM_LIGHTS 2
    out vec4 FragColor;

    in vec3 FragPos;
    in vec3 Normal;
    in vec2 TexCoord;

    struct Light {
        vec3  pos;
        vec3  color;
        float intensity;
        float kLin;      // koefisien atenuasi linear
        float kQuad;     // koefisien atenuasi kuadratik
        bool  on;
    };

    uniform Light lights[NUM_LIGHTS];   // [0] lampu meja, [1] lampu plafon

    uniform sampler2D tex;
    uniform bool  useTex;
    uniform vec3  objectColor;
    uniform vec3  emissive;
    uniform float specularStrength;
    uniform float shininess;

    uniform vec3  viewPos;
    uniform vec3  ambientColor;
    uniform float ambientStrength;
    uniform float showAmbient;    // 1 / 0  (mode demo)
    uniform float showDiffuse;
    uniform float showSpecular;

    void main()
    {
        vec3 base = objectColor;
        if (useTex) base *= texture(tex, TexCoord).rgb;

        vec3 norm = normalize(Normal);
        if (!gl_FrontFacing) norm = -norm;       // sisi dalam kap lampu / mug

        // ---- 1) AMBIENT : konstan, tidak bergantung arah/posisi cahaya
        vec3 ambient = ambientStrength * ambientColor;

        vec3 diffuse  = vec3(0.0);
        vec3 specular = vec3(0.0);
        vec3 V = normalize(viewPos - FragPos);

        for (int i = 0; i < NUM_LIGHTS; i++)
        {
            if (!lights[i].on) continue;

            vec3  toLight = lights[i].pos - FragPos;
            float dist    = length(toLight);
            vec3  L       = toLight / dist;
            float att     = 1.0 / (1.0 + lights[i].kLin * dist + lights[i].kQuad * dist * dist);
            vec3  lc      = lights[i].color * lights[i].intensity * att;

            // ---- 2) DIFFUSE : Lambert  max(N . L, 0)
            diffuse += max(dot(norm, L), 0.0) * lc;

            // ---- 3) SPECULAR : Phong  max(V . R, 0)^shininess,  R = reflect(-L, N)
            vec3 R = reflect(-L, norm);
            specular += specularStrength * pow(max(dot(V, R), 0.0), shininess) * lc;
        }

        // [TEORI] hasil = (ambient + diffuse) * warna objek + specular (+ emissive)
        vec3 result = showAmbient  * ambient * base
                    + showDiffuse  * diffuse * base
                    + showSpecular * specular
                    + emissive;
        FragColor = vec4(min(result, vec3(1.0)), 1.0);
    }
)";

// Anggota 2 Struktur data mesh dan obj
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

    Mesh(const std::vector<Vertex>& v, const std::vector<unsigned int>& i)
        : vertices(v), indices(i) { setupMesh(); }

    void Draw() const {
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }
    // Manajemen memori GPU: bebaskan VAO/VBO/EBO
    void cleanup() {
        glDeleteVertexArrays(1, &VAO);
        glDeleteBuffers(1, &VBO);
        glDeleteBuffers(1, &EBO);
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
        // layout: 0 = posisi, 1 = UV, 2 = normal  (sama dengan vertex shader)
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Position));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));
        glBindVertexArray(0);
    }
};

bool loadObj(const std::string& path, std::vector<Vertex>& outVert,
             std::vector<unsigned int>& outInd)
{
    std::cout << "Loading OBJ : " << path << " ...\n";
    std::ifstream file(path);
    if (!file.is_open()) { std::cout << "  GAGAL membuka file: " << path << "\n"; return false; }

    std::vector<glm::vec3> pos, nrm;
    std::vector<glm::vec2> uv;
    std::map<std::tuple<int,int,int>, unsigned int> cache;   // dedupe vertex
    std::vector<bool> needNormal;

    auto fix = [](int idx, size_t n) -> int {                 // OBJ 1-based / negatif -> 0-based
        if (idx > 0) return idx - 1;
        if (idx < 0) return (int)n + idx;
        return -1;
    };

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();     // file CRLF (Windows)
        std::istringstream iss(line);
        std::string prefix; iss >> prefix;

        if (prefix == "v")       { glm::vec3 p; iss >> p.x >> p.y >> p.z; pos.push_back(p); }
        else if (prefix == "vt") { glm::vec2 t; iss >> t.x >> t.y;        uv.push_back(t); }
        else if (prefix == "vn") { glm::vec3 n; iss >> n.x >> n.y >> n.z; nrm.push_back(n); }
        else if (prefix == "f") {
            std::vector<unsigned int> face;
            std::string token;
            while (iss >> token) {
                int vi = 0, ti = 0, ni = 0;
                std::string a, b, c;
                std::istringstream ts(token);
                std::getline(ts, a, '/'); std::getline(ts, b, '/'); std::getline(ts, c, '/');
                if (!a.empty()) vi = std::stoi(a);
                if (!b.empty()) ti = std::stoi(b);
                if (!c.empty()) ni = std::stoi(c);
                int p = fix(vi, pos.size()), t = fix(ti, uv.size()), n = fix(ni, nrm.size());
                if (p < 0 || p >= (int)pos.size()) { std::cout << "  Index vertex tidak valid!\n"; return false; }
                if (t >= (int)uv.size())  t = -1;
                if (n >= (int)nrm.size()) n = -1;

                auto key = std::make_tuple(p, t, n);
                auto it = cache.find(key);
                if (it == cache.end()) {
                    Vertex v;
                    v.Position  = pos[p];
                    v.TexCoords = (t >= 0) ? uv[t]  : glm::vec2(0.0f);
                    v.Normal    = (n >= 0) ? nrm[n] : glm::vec3(0.0f);
                    outVert.push_back(v);
                    needNormal.push_back(n < 0);
                    it = cache.emplace(key, (unsigned int)(outVert.size() - 1)).first;
                }
                face.push_back(it->second);
            }
            for (size_t i = 1; i + 1 < face.size(); i++) {     // triangulasi fan
                outInd.push_back(face[0]); outInd.push_back(face[i]); outInd.push_back(face[i + 1]);
            }
        }
    }
    if (outVert.empty() || outInd.empty()) { std::cout << "  Model kosong / tidak valid!\n"; return false; }

    // normal otomatis untuk vertex yang tidak punya vn
    std::vector<glm::vec3> acc(outVert.size(), glm::vec3(0.0f));
    for (size_t i = 0; i + 2 < outInd.size(); i += 3) {
        unsigned a = outInd[i], b = outInd[i+1], c = outInd[i+2];
        glm::vec3 fn = glm::cross(outVert[b].Position - outVert[a].Position,
                                  outVert[c].Position - outVert[a].Position);
        acc[a] += fn; acc[b] += fn; acc[c] += fn;
    }
    for (size_t i = 0; i < outVert.size(); i++)
        if (needNormal[i]) outVert[i].Normal = glm::length(acc[i]) > 0 ? glm::normalize(acc[i]) : glm::vec3(0, 1, 0);

    std::cout << "  OK -> vertices: " << outVert.size()
              << " | faces (triangle): " << outInd.size() / 3 << "\n";
    return true;
}

// Anggota 2 mesh prosedur(kubus,silinder, bola)
Mesh makeCube() {
    struct Face { glm::vec3 n, u, v; }; // normal, arah U, arah V
    Face faces[6] = {
        {{ 0, 0, 1}, { 1, 0, 0}, {0, 1, 0}},
        {{ 0, 0,-1}, {-1, 0, 0}, {0, 1, 0}},
        {{ 1, 0, 0}, { 0, 0,-1}, {0, 1, 0}},
        {{-1, 0, 0}, { 0, 0, 1}, {0, 1, 0}},
        {{ 0, 1, 0}, { 1, 0, 0}, {0, 0,-1}},
        {{ 0,-1, 0}, { 1, 0, 0}, {0, 0, 1}},
    };
    std::vector<Vertex> v;
    std::vector<unsigned int> idx;
    for (auto& f : faces) {
        unsigned int b = (unsigned int)v.size();
        glm::vec3 c = f.n * 0.5f;
        v.push_back({c - f.u * 0.5f - f.v * 0.5f, {0, 0}, f.n});
        v.push_back({c + f.u * 0.5f - f.v * 0.5f, {1, 0}, f.n});
        v.push_back({c + f.u * 0.5f + f.v * 0.5f, {1, 1}, f.n});
        v.push_back({c - f.u * 0.5f + f.v * 0.5f, {0, 1}, f.n});
        unsigned int t[6] = {0, 1, 2, 2, 3, 0};
        for (unsigned int k : t) idx.push_back(b + k);
    }
    return Mesh(v, idx);
}

Mesh makeCylinder(float rBottom, float rTop, int seg, bool caps) {
    std::vector<Vertex> v;
    std::vector<unsigned int> idx;
    const float PI = 3.14159265f;
    glm::vec2 slope(rBottom - rTop, 1.0f);
    for (int i = 0; i <= seg; i++) {
        float a = 2.0f * PI * i / seg;
        float c = std::cos(a), s = std::sin(a);
        glm::vec3 n = glm::normalize(glm::vec3(c, slope.x, s));
        v.push_back({{rBottom * c, -0.5f, rBottom * s}, {(float)i / seg, 0.0f}, n});
        v.push_back({{rTop * c,     0.5f, rTop * s},    {(float)i / seg, 1.0f}, n});
    }
    for (int i = 0; i < seg; i++) {
        unsigned int a = i * 2, b = i * 2 + 1, c = i * 2 + 2, d = i * 2 + 3;
        unsigned int t[6] = {a, c, b, b, c, d};
        for (unsigned int k : t) idx.push_back(k);
    }
    if (caps) {
        for (int side = 0; side < 2; side++) {
            float y = side ? 0.5f : -0.5f;
            float r = side ? rTop : rBottom;
            glm::vec3 n(0, side ? 1.0f : -1.0f, 0);
            unsigned int center = (unsigned int)v.size();
            v.push_back({{0, y, 0}, {0.5f, 0.5f}, n});
            for (int i = 0; i <= seg; i++) {
                float a = 2.0f * PI * i / seg;
                v.push_back({{r * std::cos(a), y, r * std::sin(a)},
                             {0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a)}, n});
            }
            for (int i = 0; i < seg; i++) {
                if (side) { idx.push_back(center); idx.push_back(center + 2 + i); idx.push_back(center + 1 + i); }
                else      { idx.push_back(center); idx.push_back(center + 1 + i); idx.push_back(center + 2 + i); }
            }
        }
    }
    return Mesh(v, idx);
}

// Bola berdiameter 1
Mesh makeSphere(int stacks, int sectors) {
    std::vector<Vertex> v;
    std::vector<unsigned int> idx;
    const float PI = 3.14159265f;
    for (int i = 0; i <= stacks; i++) {
        float phi = PI * i / stacks;
        for (int j = 0; j <= sectors; j++) {
            float th = 2.0f * PI * j / sectors;
            glm::vec3 n(std::sin(phi) * std::cos(th), std::cos(phi), std::sin(phi) * std::sin(th));
            v.push_back({n * 0.5f, {(float)j / sectors, (float)i / stacks}, n});
        }
    }
    for (int i = 0; i < stacks; i++)
        for (int j = 0; j < sectors; j++) {
            unsigned int a = i * (sectors + 1) + j, b = a + sectors + 1;
            unsigned int t[6] = {a, b, a + 1, a + 1, b, b + 1};
            for (unsigned int k : t) idx.push_back(k);
        }
    return Mesh(v, idx);
}

// Muat file .obj ke Mesh. Jika gagal, program berhenti dengan pesan (bebas crash).
Mesh loadModel(const std::string& path, bool& ok) {
    std::vector<Vertex> v; std::vector<unsigned int> i;
    ok = loadObj(path, v, i);
    if (!ok) { v.push_back({{0,0,0},{0,0},{0,1,0}}); v.push_back({{0,0,0},{0,0},{0,1,0}});
               v.push_back({{0,0,0},{0,0},{0,1,0}}); i = {0, 1, 2}; }   // mesh kosong aman
    return Mesh(v, i);
}

// shader & tekstur
unsigned int compileShader(GLenum type, const char* src) {
    unsigned int s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    int ok; char log[1024];
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { glGetShaderInfoLog(s, 1024, NULL, log); std::cout << "Shader error:\n" << log << "\n"; }
    return s;
}
unsigned int createProgram(const char* vs, const char* fs) {
    unsigned int v = compileShader(GL_VERTEX_SHADER, vs);
    unsigned int f = compileShader(GL_FRAGMENT_SHADER, fs);
    unsigned int p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f);
    glLinkProgram(p);
    int ok; char log[1024];
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { glGetProgramInfoLog(p, 1024, NULL, log); std::cout << "Link error:\n" << log << "\n"; }
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

// anggota 2 texture mapping
std::vector<unsigned int> gTextures;// semua tekstur -> untuk toggle filter & cleanup
bool nearestFilter = false; //F

void applyFilter(unsigned int tex) {
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, nearestFilter ? GL_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearestFilter ? GL_NEAREST : GL_LINEAR);
}
void applyFilterAll() { for (unsigned int t : gTextures) applyFilter(t); }

unsigned int loadTexture(const char* path) {
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT);// tiling horizontal
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);// tiling vertikal

    int w, h, ch;
    stbi_set_flip_vertically_on_load(true);// PNG/JPG origin kiri-atas, OpenGL kiri-bawah
    unsigned char* data = stbi_load(path, &w, &h, &ch, 0);
    if (data) {
        GLenum fmt = (ch == 4) ? GL_RGBA : (ch == 1 ? GL_RED : GL_RGB);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);// lebar baris tidak kelipatan 4 -> hindari miring
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        std::cout << "Tekstur dimuat : " << path << " (" << w << "x" << h << ")\n";
    } else {
        std::cout << "Gagal memuat tekstur : " << path << " (pakai putih)\n";
        unsigned char white[3] = {255, 255, 255};
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, white);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    stbi_image_free(data);
    gTextures.push_back(tex);
    applyFilter(tex);
    return tex;
}

//  Callback GLFW
void framebuffer_size_callback(GLFWwindow*, int width, int height) {
    if (height == 0) return;                    // jendela di-minimize -> hindari bagi nol
    SCR_WIDTH = width; SCR_HEIGHT = height;
    glViewport(0, 0, width, height);
}

// Anggota 1 Orientasi kamera dengan mouse
void mouse_callback(GLFWwindow*, double xpos, double ypos) {
    if (!mouseCaptured) return;
    if (firstMouse) { lastX = (float)xpos; lastY = (float)ypos; firstMouse = false; }
    float xoff = ((float)xpos - lastX) * 0.1f;          // sensitivitas
    float yoff = (lastY - (float)ypos) * 0.1f;          // dibalik: y layar ke bawah
    lastX = (float)xpos; lastY = (float)ypos;
    yaw   += xoff;
    pitch += yoff;
    if (pitch >  89.0f) pitch =  89.0f;
    if (pitch < -89.0f) pitch = -89.0f;
    updateCameraFront();
}

// Anggota 1 zoom dengan scroll FOV (Perspektif) dan ukuran frustum (ortho)
void scroll_callback(GLFWwindow*, double, double yoff) {
    if (useOrtho) {
        orthoSize -= (float)yoff * 0.3f;
        orthoSize = glm::clamp(orthoSize, 1.0f, 10.0f);
    } else {
        fov -= (float)yoff * 2.0f;// FOV kecil = zoom in
        fov = glm::clamp(fov, 20.0f, 90.0f);
    }
}

void key_callback(GLFWwindow* window, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    switch (key) {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, true); break;

    // anggota proyeksi
    case GLFW_KEY_P:
        toggleProjection(); titleDirty = true;
        std::cout << "Proyeksi : " << (useOrtho ? "ORTHOGRAPHIC (isometrik)" : "PERSPECTIVE") << "\n";
        break;
    case GLFW_KEY_TAB:
        mouseCaptured = !mouseCaptured; firstMouse = true;
        glfwSetInputMode(window, GLFW_CURSOR, mouseCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        break;

    // Anggota 3 Pencahayaan & animasi
    case GLFW_KEY_L:
        lampOn = !lampOn; titleDirty = true;
        std::cout << "Lampu meja : " << (lampOn ? "MENYALA (ambient + diffuse + specular)" : "MATI (hanya ambient + lampu plafon)") << "\n";
        break;
    case GLFW_KEY_O:
        ceilingOn = !ceilingOn; titleDirty = true;
        std::cout << "Lampu plafon : " << (ceilingOn ? "ON" : "OFF") << "\n";
        break;
    case GLFW_KEY_1: case GLFW_KEY_2: case GLFW_KEY_3: case GLFW_KEY_4:
        lightMode = key - GLFW_KEY_0; titleDirty = true;
        std::cout << "Mode cahaya : " << modeName() << "\n";
        break;
    case GLFW_KEY_R: lampPos = LAMP_HOME; break;
    case GLFW_KEY_SPACE: paused = !paused; titleDirty = true; break;
    case GLFW_KEY_V:
        vsyncOn = !vsyncOn; glfwSwapInterval(vsyncOn ? 1 : 0); titleDirty = true;
        std::cout << "V-Sync : " << (vsyncOn ? "ON" : "OFF") << " (animasi harus tetap sama cepat)\n";
        break;

    // Anggota 2 filtering tekstur
    case GLFW_KEY_F:
        nearestFilter = !nearestFilter; applyFilterAll(); titleDirty = true;
        std::cout << "Filter tekstur : " << (nearestFilter ? "GL_NEAREST" : "GL_LINEAR + mipmap") << "\n";
        break;
    }
}

// anggota 1 navigasi keyboard dan anggota 3 gerakan lampu pake panah
void processInput(GLFWwindow* window, float dt) {
    // kecepatan = jarak/detik * dt  -> jarak per frame ikut dt (frame-rate)
    float speed = 2.5f * dt;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 2.0f;
    // vektor kanan = front x up (dinormalisasi)
    glm::vec3 right = glm::normalize(glm::cross(cameraFront, cameraUp));
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) cameraPos += cameraFront * speed;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) cameraPos -= cameraFront * speed;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) cameraPos -= right * speed;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) cameraPos += right * speed;
    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) cameraPos.y += speed;
    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) cameraPos.y -= speed;

    // Perspective : kamera tetap di dalam ruangan. Ortho : bebas (sudut pandang dari luar).
    float lim = useOrtho ? 12.0f : 2.8f;
    cameraPos.x = glm::clamp(cameraPos.x, -lim, lim);
    cameraPos.z = glm::clamp(cameraPos.z, -lim, lim);
    cameraPos.y = glm::clamp(cameraPos.y, 0.3f, useOrtho ? 12.0f : 2.85f);

    // Anggota 3 geser sumber cahaya (lampu meja) dengan tombol panah
    float ls = 0.6f * dt;
    if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) lampPos.x -= ls;
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) lampPos.x += ls;
    if (glfwGetKey(window, GLFW_KEY_UP)    == GLFW_PRESS) lampPos.z -= ls;
    if (glfwGetKey(window, GLFW_KEY_DOWN)  == GLFW_PRESS) lampPos.z += ls;
    lampPos.x = glm::clamp(lampPos.x, 0.42f, 0.72f);      // tetap di atas meja,
    lampPos.z = glm::clamp(lampPos.z, -2.85f, -2.35f);    // tidak menabrak laptop/mug
}

//  Material dan fungsi gambar
struct Material {
    glm::vec3 color    = glm::vec3(1.0f);
    unsigned int tex   = 0;                    // 0 = tanpa tekstur
    glm::vec2 uvScale  = glm::vec2(1.0f);      // >1 = tekstur diulang (tiling)
    glm::vec3 emissive = glm::vec3(0.0f);
    float specular     = 0.1f;
    float shininess    = 32.0f;
};

unsigned int gProgram;

// agar glGetUniformLocation tidak dipanggil berulang tiap objek/frame
int U(const std::string& name) {
    static std::unordered_map<std::string, int> cache;
    auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    int loc = glGetUniformLocation(gProgram, name.c_str());
    cache[name] = loc;
    return loc;
}

void drawMesh(const Mesh& mesh, const glm::mat4& model, const Material& m) {
    glUniformMatrix4fv(U("model"), 1, GL_FALSE, glm::value_ptr(model));
    glm::mat3 nm = glm::transpose(glm::inverse(glm::mat3(model)));
    glUniformMatrix3fv(U("normalMatrix"), 1, GL_FALSE, glm::value_ptr(nm));
    glUniform3fv(U("objectColor"), 1, glm::value_ptr(m.color));
    glUniform3fv(U("emissive"),    1, glm::value_ptr(m.emissive));
    glUniform2fv(U("uvScale"),     1, glm::value_ptr(m.uvScale));
    glUniform1f(U("specularStrength"), m.specular);
    glUniform1f(U("shininess"),        m.shininess);
    glUniform1i(U("useTex"), m.tex != 0);
    if (m.tex) { glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m.tex); }
    mesh.Draw();
}

// anggota 1 model matrix translate * scale 
glm::mat4 TS(glm::vec3 pos, glm::vec3 size) {
    return glm::scale(glm::translate(glm::mat4(1.0f), pos), size);
}

int main() {
    if (!glfwInit()) { std::cout << "Gagal inisialisasi GLFW\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Kelompok 6 - Studio Mini", NULL, NULL);
    if (!window) { std::cout << "Gagal membuat window\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSwapInterval(1); // V-Sync ON (toggle: V)

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cout << "Gagal memuat GLAD\n"; return -1; }

    // Anggota 1 Dept test
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    gProgram = createProgram(vertexShaderSource, fragmentShaderSource);
    updateCameraFront();

    // anggota 2 mesh
    Mesh cube     = makeCube();
    Mesh cylinder = makeCylinder(0.5f, 0.5f, 32, true);
    Mesh sphere   = makeSphere(16, 32);

    // Model .obj eksternal
    bool okLamp, okMug;
    Mesh lampMesh   = loadModel("lampu2.obj", okLamp); // model 1 : lampu meja
    Mesh mugMesh    = loadModel("mug.obj",        okMug); // model 2 : mug kopi
    if (!okLamp || !okMug )
        std::cout << "PERINGATAN: ada model gagal dimuat. Pastikan file .obj satu folder dgn .exe\n";

    //anggota 2 tekstur
    unsigned int texFloor   = loadTexture("lantai_kayu.jpg");
    unsigned int texWall    = loadTexture("dinding.jpg");
    unsigned int texDesk    = loadTexture("kayu.jpg");
    unsigned int texPoster  = loadTexture("poster_identitas.jpeg");   // identitas kelompok + NIM

    // material
    Material mWall;    mWall.tex = texWall; mWall.uvScale = glm::vec2(4.0f, 2.0f); mWall.specular = 0.02f;
    Material mCeiling; mCeiling.color = glm::vec3(0.93f); mCeiling.specular = 0.02f;
    Material mFloor;   mFloor.tex = texFloor; mFloor.uvScale = glm::vec2(3.0f, 3.0f); mFloor.specular = 0.25f; mFloor.shininess = 48.0f;
    Material mDesk;    mDesk.tex = texDesk; mDesk.uvScale = glm::vec2(1.2f, 0.7f); mDesk.specular = 0.2f;
    Material mDeskLeg; mDeskLeg.tex = texDesk; mDeskLeg.color = glm::vec3(0.75f); mDeskLeg.uvScale = glm::vec2(0.15f, 0.8f);
    Material mFabric;  mFabric.color = glm::vec3(0.18f, 0.32f, 0.52f); mFabric.specular = 0.05f;
    Material mMetal;   mMetal.color = glm::vec3(0.55f, 0.56f, 0.60f); mMetal.specular = 0.9f; mMetal.shininess = 96.0f;
    Material mBlade;   mBlade.tex = texDesk; mBlade.color = glm::vec3(0.85f, 0.75f, 0.65f); mBlade.uvScale = glm::vec2(0.5f, 0.2f);
    Material mFrame;   mFrame.color = glm::vec3(0.12f, 0.08f, 0.06f);
    Material mPoster;  mPoster.tex = texPoster; mPoster.specular = 0.05f;
    Material mDark;    mDark.color = glm::vec3(0.10f, 0.10f, 0.11f); mDark.specular = 0.5f;
    Material mMug;     mMug.color = glm::vec3(0.95f, 0.95f, 0.95f); mMug.specular = 0.7f; mMug.shininess = 64.0f;

    // info kontrol
    std::cout << "\n===== Kelompok 6 - Studio Mini : KONTROL =====\n"
              << "[W A S D] gerak  [Q/E] turun/naik  [Shift] cepat  [Mouse] lihat  [Scroll] zoom\n"
              << "[P] Perspective/Ortho   [L] lampu meja   [O] lampu plafon   [Panah] geser lampu\n"
              << "[1] Phong  [2] Ambient  [3] Diffuse  [4] Specular   [F] filter tekstur\n"
              << "[V] V-Sync   [Spasi] pause   [R] reset lampu   [TAB] kursor   [ESC] keluar\n";

    // anggota 3 timer
    float deltaTime = 0.0f, lastFrame = (float)glfwGetTime();
    float fanAngle  = 0.0f;// derajat
    const float fanSpeed = 360.0f;// derajat / detik (konstan)
    float fpsTimer = 0.0f; int fpsCount = 0;

    // Render LOOP
    while (!glfwWindowShouldClose(window)) {
        // anggota 3deltaTime + clamping anti-frame-spike
        float now = (float)glfwGetTime();
        deltaTime = now - lastFrame;
        lastFrame = now;
        if (deltaTime > 0.1f) deltaTime = 0.1f;
        if (deltaTime < 0.0f) deltaTime = 0.0f;

        processInput(window, deltaTime);

        //anggota 3 animasi otonom
        float animDt = paused ? 0.0f : deltaTime;
        fanAngle    += fanSpeed * animDt;// objek 1 : kipas berputar konstan
        if (fanAngle > 360.0f) fanAngle -= 360.0f;

        // judul jendela: status + FPS
        fpsTimer += deltaTime; fpsCount++;
        if (titleDirty || fpsTimer >= 1.0f) {
            std::string t = std::string("Kelompok 6 - Studio Mini | ")
                          + (useOrtho ? "Ortho" : "Perspective")
                          + " | Lampu: " + (lampOn ? "ON" : "OFF")
                          + " | Mode: " + modeName()
                          + " | VSync: " + (vsyncOn ? "ON" : "OFF")
                          + " | FPS: " + std::to_string(fpsTimer > 0 ? (int)(fpsCount / fpsTimer) : 0);
            glfwSetWindowTitle(window, t.c_str());
            titleDirty = false;
            if (fpsTimer >= 1.0f) { fpsTimer = 0.0f; fpsCount = 0; }
        }

        glClearColor(0.05f, 0.05f, 0.07f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(gProgram);

        // anggota 1 projection & view
        float aspect = (float)SCR_WIDTH / (float)SCR_HEIGHT;
        glm::mat4 projection;
        if (useOrtho) {

            projection = glm::ortho(-orthoSize * aspect, orthoSize * aspect,
                                    -orthoSize, orthoSize, 0.1f, 100.0f);
        } else {
            projection = glm::perspective(glm::radians(fov), aspect, 0.05f, 50.0f);
        }
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glUniformMatrix4fv(U("projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(U("view"),       1, GL_FALSE, glm::value_ptr(view));
        glUniform1i(U("tex"), 0);

        // anggota 3 uniform pencahayaan
        const glm::vec3 bulbPos     = lampPos + glm::vec3(0.0f, 0.50f, 0.0f); // bohlam di dalam kap
        const glm::vec3 ceilingPos  = glm::vec3(0.0f, 2.80f, 0.0f);
        glUniform3f(U("ambientColor"), 0.90f, 0.93f, 1.00f);
        glUniform1f(U("ambientStrength"), 0.22f);
        glUniform1f(U("showAmbient"),  lightMode == 1 || lightMode == 2 ? 1.0f : 0.0f);
        glUniform1f(U("showDiffuse"),  lightMode == 1 || lightMode == 3 ? 1.0f : 0.0f);
        glUniform1f(U("showSpecular"), lightMode == 1 || lightMode == 4 ? 1.0f : 0.0f);
        glUniform3fv(U("viewPos"), 1, glm::value_ptr(cameraPos));
        // Light 0 : lampu meja (hangat, terang, jangkauan pendek)
        glUniform3fv(U("lights[0].pos"), 1, glm::value_ptr(bulbPos));
        glUniform3f (U("lights[0].color"), 1.0f, 0.88f, 0.62f);
        glUniform1f (U("lights[0].intensity"), 4.0f);
        glUniform1f (U("lights[0].kLin"),  0.5f);
        glUniform1f (U("lights[0].kQuad"), 0.9f);
        glUniform1i (U("lights[0].on"), lampOn);
        // Light 1 : lampu plafon (putih, lembut, jangkauan luas)
        glUniform3fv(U("lights[1].pos"), 1, glm::value_ptr(ceilingPos));
        glUniform3f (U("lights[1].color"), 1.0f, 0.97f, 0.92f);
        glUniform1f (U("lights[1].intensity"), 1.0f);
        glUniform1f (U("lights[1].kLin"),  0.09f);
        glUniform1f (U("lights[1].kQuad"), 0.032f);
        glUniform1i (U("lights[1].on"), ceilingOn);

        // Anggota 2 tata letak scene dan anggota 1 model matrix
        drawMesh(cube, TS({0, -0.05f, 0}, {6.0f, 0.1f, 6.0f}), mFloor);// lantai kayu (tiling)
        drawMesh(cube, TS({0, 1.5f, -3.05f}, {6.2f, 3.0f, 0.1f}), mWall);// dinding belakang
        drawMesh(cube, TS({-3.05f, 1.5f, 0}, {0.1f, 3.0f, 6.2f}), mWall);// dinding kiri
        if (!useOrtho) {
            drawMesh(cube, TS({0, 3.05f, 0}, {6.2f, 0.1f, 6.2f}), mCeiling);// plafon
            drawMesh(cube, TS({0, 1.5f,  3.05f}, {6.2f, 3.0f, 0.1f}), mWall);// dinding depan
            drawMesh(cube, TS({ 3.05f, 1.5f, 0}, {0.1f, 3.0f, 6.2f}), mWall);// dinding kanan
        }

        // poster identitas kelompok (dinding belakang) bingkai + poster
        drawMesh(cube, TS({0, 1.75f, -2.99f}, {0.90f, 1.22f, 0.02f}), mFrame);
        drawMesh(cube, TS({0, 1.75f, -2.974f}, {0.80f, 1.10f, 0.012f}), mPoster);

        // meja
        const glm::vec3 deskC(0.0f, 0.0f, -2.55f);
        drawMesh(cube, TS(deskC + glm::vec3(0, 0.725f, 0), {1.6f, 0.05f, 0.75f}), mDesk);          // papan (atas y=0.75)
        const float lx = 0.74f, lz = 0.32f;
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2)
                drawMesh(cube, TS(deskC + glm::vec3(sx * lx, 0.35f, sz * lz), {0.06f, 0.70f, 0.06f}), mDeskLeg);
        drawMesh(cube, TS(deskC + glm::vec3(0, 0.50f, -lz), {1.5f, 0.35f, 0.02f}), mDeskLeg);      // panel belakang

        // anggota 3
        {
            glm::mat4 chairM = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -1.75f));
            //chairM = glm::rotate(chairM, glm::radians(chairSwivel), glm::vec3(0, 1, 0));
            drawMesh(cube, chairM * TS({0, 0.45f, 0},        {0.46f, 0.06f, 0.46f}), mFabric);    // dudukan
            drawMesh(cube, chairM * TS({0, 0.76f, 0.21f},    {0.46f, 0.52f, 0.05f}), mFabric);    // sandaran
            for (int sx = -1; sx <= 1; sx += 2)
                for (int sz = -1; sz <= 1; sz += 2)
                    drawMesh(cube, chairM * TS({sx * 0.19f, 0.21f, sz * 0.19f}, {0.04f, 0.42f, 0.04f}), mDeskLeg);
        }

        // laptop (alas + layar miring)
        {
            glm::vec3 lapC(-0.12f, 0.75f, -2.60f);
            Material mScreen; mScreen.color = glm::vec3(0.05f, 0.07f, 0.10f); mScreen.emissive = glm::vec3(0.05f, 0.12f, 0.22f); mScreen.specular = 0.8f;
            drawMesh(cube, TS(lapC + glm::vec3(0, 0.0075f, 0), {0.34f, 0.015f, 0.24f}), mDark);
            glm::mat4 m = glm::translate(glm::mat4(1.0f), lapC + glm::vec3(0, 0.015f, -0.115f));
            m = glm::rotate(m, glm::radians(-15.0f), glm::vec3(1, 0, 0));
            m = glm::translate(m, glm::vec3(0, 0.11f, 0));
            m = glm::scale(m, glm::vec3(0.34f, 0.22f, 0.010f));
            drawMesh(cube, m, mScreen);
        }
        // Anggota 2 mug.obj
        drawMesh(mugMesh, TS({0.22f, 0.75f, -2.42f}, {1.0f, 1.0f, 1.0f}), mMug);


        // anggota 2 lampu_obj + bohlam 
        {
            Material mLampObj = mMetal; mLampObj.color = glm::vec3(0.90f, 0.90f, 0.90f);   // warna kap lampu
            if (lampOn) mLampObj.emissive = glm::vec3(0.05f, 0.04f, 0.015f);
            const float lampScale = 0.7f;     // 1.0 = ukuran asli, 1.5 = 1.5x lebih besar, 0.7 = lebih kecil
            glm::mat4 lm = glm::translate(glm::mat4(1.0f), lampPos);
            lm = glm::scale(lm, glm::vec3(lampScale));
            drawMesh(lampMesh, lm, mLampObj);
            Material mBulb; mBulb.color = glm::vec3(0.9f);
            mBulb.emissive = lampOn ? glm::vec3(1.0f, 0.92f, 0.70f) : glm::vec3(0.0f);
            drawMesh(sphere, TS(bulbPos, {0.07f, 0.07f, 0.07f}), mBulb);
        }

        // anggota 3 fanAngle
        const float fanY = 2.50f;
        drawMesh(cylinder, TS({0, 2.97f, 0}, {0.16f, 0.06f, 0.16f}), mMetal);// kanopi
        drawMesh(cylinder, TS({0, 2.74f, 0}, {0.03f, 0.40f, 0.03f}), mMetal);// tiang
        drawMesh(cylinder, TS({0, fanY, 0},  {0.26f, 0.10f, 0.26f}), mDark);// motor
        drawMesh(cylinder, TS({0, fanY - 0.07f, 0}, {0.12f, 0.05f, 0.12f}), mMetal);
        for (int i = 0; i < 4; i++) {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(0, fanY - 0.02f, 0));
            m = glm::rotate(m, glm::radians(fanAngle + i * 90.0f), glm::vec3(0, 1, 0));
            m = glm::translate(m, glm::vec3(0.48f, 0, 0));
            m = glm::rotate(m, glm::radians(12.0f), glm::vec3(1, 0, 0)); // sudut pitch bilah
            m = glm::scale(m, glm::vec3(0.62f, 0.015f, 0.16f));
            drawMesh(cube, m, mBlade);
        }
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    cube.cleanup(); cylinder.cleanup(); sphere.cleanup();
    lampMesh.cleanup(); mugMesh.cleanup();
    if (!gTextures.empty()) glDeleteTextures((GLsizei)gTextures.size(), gTextures.data());
    glDeleteProgram(gProgram);
    glfwTerminate();
    return 0;
}