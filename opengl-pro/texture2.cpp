#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <string>
#include <vector>
#include <cmath>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

// =====================================================================
// STATE EKSPERIMEN (diubah saat program berjalan lewat keyboard)
//   Tombol 1 : GL_LINEAR / GL_LINEAR                (kode asli, buram)
//   Tombol 2 : GL_NEAREST / GL_NEAREST              (tajam, berpiksel)
//   Tombol 3 : LINEAR_MIPMAP_LINEAR / GL_LINEAR     (halus + anti-aliasing)
//   Tombol 4 : LINEAR_MIPMAP_LINEAR / GL_NEAREST    (tajam + minim shimmering)
//   Tombol D : ON/OFF depth test (OFF = glDisable + tanpa GL_DEPTH_BUFFER_BIT)
//   Tombol T : skala UV sisi DEPAN kubus: 1.0 -> 2.0 -> 3.0 -> 1.0 ...
//   Tombol W : mode wrap: REPEAT -> MIRRORED_REPEAT -> CLAMP_TO_EDGE -> CLAMP_TO_BORDER
//   ESC      : keluar
// =====================================================================
struct ExperimentState {
    int  filterMode = 1;     // 1..4
    bool depthTest  = true;
    int  uvScaleIdx = 0;     // indeks ke array uvScales
    int  wrapIdx    = 0;     // indeks ke array wrapModes
    bool dirtyTexture = true;
    bool dirtyUV      = true;
    bool dirtyTitle   = true;
} g;

const float uvScales[] = {1.0f, 2.0f, 3.0f};
const GLint wrapModes[] = {GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_BORDER};
const char* wrapNames[] = {"GL_REPEAT", "GL_MIRRORED_REPEAT", "GL_CLAMP_TO_EDGE", "GL_CLAMP_TO_BORDER"};
const char* filterNames[] = {
    "", 
    "MIN=GL_LINEAR, MAG=GL_LINEAR (asli)",
    "MIN=GL_NEAREST, MAG=GL_NEAREST",
    "MIN=LINEAR_MIPMAP_LINEAR, MAG=GL_LINEAR",
    "MIN=LINEAR_MIPMAP_LINEAR, MAG=GL_NEAREST"
};

const char *vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;
    layout (location = 1) in vec2 aTexCoord;

    out vec2 TexCoord;
    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    void main()
    {
       gl_Position = projection * view * model * vec4(aPos, 1.0);
       TexCoord = vec2(aTexCoord.x, aTexCoord.y);
    }
)";

const char *fragmentShaderSource = R"(
    #version 330 core
    out vec4 FragColor;
    in vec2 TexCoord;

    uniform sampler2D texture1;
    
    void main()
    {
        FragColor = texture(texture1, TexCoord);
    }
)";

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void processInput(GLFWwindow *window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
}

// Callback keyboard: dipanggil sekali per penekanan tombol (tidak berulang tiap frame)
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action != GLFW_PRESS) return;
    switch (key) {
        case GLFW_KEY_1: g.filterMode = 1; g.dirtyTexture = true; break;
        case GLFW_KEY_2: g.filterMode = 2; g.dirtyTexture = true; break;
        case GLFW_KEY_3: g.filterMode = 3; g.dirtyTexture = true; break;
        case GLFW_KEY_4: g.filterMode = 4; g.dirtyTexture = true; break;
        case GLFW_KEY_D: g.depthTest = !g.depthTest; break;
        case GLFW_KEY_T: g.uvScaleIdx = (g.uvScaleIdx + 1) % 3; g.dirtyUV = true; break;
        case GLFW_KEY_W: g.wrapIdx = (g.wrapIdx + 1) % 4; g.dirtyTexture = true; break;
        default: return;
    }
    g.dirtyTitle = true;
}

// Mengecek error kompilasi shader / link program
void checkCompile(unsigned int obj, bool isProgram, const char* name) {
    int ok; char log[1024];
    if (isProgram) {
        glGetProgramiv(obj, GL_LINK_STATUS, &ok);
        if (!ok) { glGetProgramInfoLog(obj, 1024, NULL, log); std::cout << "Link error (" << name << "): " << log << std::endl; }
    } else {
        glGetShaderiv(obj, GL_COMPILE_STATUS, &ok);
        if (!ok) { glGetShaderInfoLog(obj, 1024, NULL, log); std::cout << "Compile error (" << name << "): " << log << std::endl; }
    }
}

void setupVAO(unsigned int& vao, unsigned int& vbo, const float* vertices, size_t sizeByte) {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeByte, vertices, GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}

// Menerapkan parameter wrap & filter ke texture yang sedang aktif
void applyTextureParams(unsigned int tex) {
    glBindTexture(GL_TEXTURE_2D, tex);

    // --- Wrap mode (perilaku saat koordinat tekstur di luar 0.0 - 1.0) ---
    GLint wrap = wrapModes[g.wrapIdx];
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    float borderColor[] = {1.0f, 0.0f, 1.0f, 1.0f};   // magenta, hanya dipakai GL_CLAMP_TO_BORDER
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    // --- Filter ---
    // MIN_FILTER dipakai saat tekstur DIPERKECIL (texel < 1 piksel layar)
    // MAG_FILTER dipakai saat tekstur DIPERBESAR (1 texel > 1 piksel layar)
    GLint minF, magF;
    switch (g.filterMode) {
        case 2:  minF = GL_NEAREST;                magF = GL_NEAREST; break;
        case 3:  minF = GL_LINEAR_MIPMAP_LINEAR;   magF = GL_LINEAR;  break;
        case 4:  minF = GL_LINEAR_MIPMAP_LINEAR;   magF = GL_NEAREST; break;
        default: minF = GL_LINEAR;                 magF = GL_LINEAR;  break;
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minF);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magF);
}

// Mengubah UV sisi DEPAN (vertex index 6..11) menjadi 0..k lalu upload ulang ke GPU
void updateFrontFaceUV(unsigned int vbo, const std::vector<float>& original, float k) {
    std::vector<float> v = original;
    for (int i = 6; i < 12; ++i) {            // 6 vertex sisi depan
        v[i * 5 + 3] *= k;                    // u (nilai asli 0 atau 1)
        v[i * 5 + 4] *= k;                    // v (nilai asli 0 atau 1)
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, v.size() * sizeof(float), v.data());
}

int main() {
    if (!glfwInit()) return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Texture Mapping", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetKeyCallback(window, key_callback);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    // glEnable(GL_DEPTH_TEST) sekarang dikontrol di dalam render loop (tombol D)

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
    checkCompile(objShaderProgram, true, "program");
    glDeleteShader(objVertexShader);      // PERBAIKAN: kode asli salah menghapus objShaderProgram
    glDeleteShader(objFragmentShader);

    float cubeVertices[] = {
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f,   //Belakang
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f, 
         0.5f,  0.5f, -0.5f,  1.0f,  1.0f, 
         0.5f,  0.5f, -0.5f,  1.0f,  1.0f, 
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f, 
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, 

        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  //Depan (vertex index 6..11)
         0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  
         0.5f,  0.5f,  0.5f,  1.0f,  1.0f,  
         0.5f,  0.5f,  0.5f,  1.0f,  1.0f,  
        -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  

        -0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  //Kiri
        -0.5f,  0.5f, -0.5f,  1.0f,  1.0f, 
        -0.5f, -0.5f, -0.5f,  0.0f,  1.0f,   
        -0.5f, -0.5f, -0.5f,  0.0f,  1.0f,  
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  
        -0.5f,  0.5f,  0.5f,  1.0f,  0.0f,   

         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  //Kanan
         0.5f,  0.5f, -0.5f,  1.0f,  1.0f,  
         0.5f, -0.5f, -0.5f,  0.0f,  1.0f,  
         0.5f, -0.5f, -0.5f,  0.0f,  1.0f,  
         0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  

        -0.5f, -0.5f, -0.5f,  0.0f,  1.0f,  //Bawah
         0.5f, -0.5f, -0.5f,  1.0f,  1.0f,  
         0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  
         0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  
        -0.5f, -0.5f, -0.5f,  0.0f,  1.0f,  

        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  //Atas
         0.5f,  0.5f, -0.5f,  1.0f,  1.0f,  
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  // PERBAIKAN: asli (1.0, 1.0) -> seharusnya (1.0, 0.0)
        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  
    };

    // Simpan salinan data asli untuk eksperimen UV sisi depan
    std::vector<float> originalVertices(cubeVertices, cubeVertices + sizeof(cubeVertices) / sizeof(float));

    unsigned int sqVAO, sqVBO;
    setupVAO(sqVAO, sqVBO, cubeVertices, sizeof(cubeVertices));
    
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    int width, height, nrChannels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char *data = stbi_load("texture_kayu.jpg", &width, &height, &nrChannels, 0);
    if (data)
    {
        GLenum format = (nrChannels == 4) ? GL_RGBA : GL_RGB;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);   // aman untuk gambar RGB yang lebarnya bukan kelipatan 4
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, 
            GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);         // wajib agar mode MIPMAP (tombol 3 & 4) berfungsi
        std::cout << "Tekstur dimuat: " << width << "x" << height << ", channel = " << nrChannels << std::endl;
    }
    else
        std::cout << "Gagal memuat tekstur" << std::endl;
    stbi_image_free(data);

    glUseProgram(objShaderProgram);
    glUniform1i(glGetUniformLocation(objShaderProgram, "texture1"), 0);

    while (!glfwWindowShouldClose(window)) {
        processInput(window);

        // ---- Terapkan perubahan eksperimen bila ada ----
        if (g.dirtyTexture) { applyTextureParams(texture); g.dirtyTexture = false; }
        if (g.dirtyUV) { updateFrontFaceUV(sqVBO, originalVertices, uvScales[g.uvScaleIdx]); g.dirtyUV = false; }
        if (g.dirtyTitle) {
            std::string title = std::string("Filter: ") + filterNames[g.filterMode]
                + " | Depth: " + (g.depthTest ? "ON" : "OFF")
                + " | UV depan: 0.." + std::to_string((int)uvScales[g.uvScaleIdx])
                + " | Wrap: " + wrapNames[g.wrapIdx];
            glfwSetWindowTitle(window, title.c_str());
            std::cout << title << std::endl;
            g.dirtyTitle = false;
        }

        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);

        // ---- Depth test ON/OFF ----
        // ON : glEnable(GL_DEPTH_TEST) + depth buffer di-clear tiap frame
        // OFF: glDisable(GL_DEPTH_TEST) + GL_DEPTH_BUFFER_BIT dihilangkan dari glClear
        GLbitfield clearMask = GL_COLOR_BUFFER_BIT;
        if (g.depthTest) {
            glEnable(GL_DEPTH_TEST);
            clearMask |= GL_DEPTH_BUFFER_BIT;
        } else {
            glDisable(GL_DEPTH_TEST);
        }
        glClear(clearMask);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUseProgram(objShaderProgram);

        float aspect = static_cast<float>(SCR_WIDTH) / static_cast<float>(SCR_HEIGHT);
        glm::mat4 projection = glm::perspective
            (glm::radians(45.0f), aspect, 0.1f, 100.f);
        glm::mat4 view = glm::mat4(1.0f);
        view = glm::translate(view, glm::vec3(0.0f, 0.0f, -3.0f));
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::rotate(model, (float)glfwGetTime() * glm::radians(50.0f), 
        glm::vec3(0.5f, 1.0f, 0.0f));

        glUniformMatrix4fv(glGetUniformLocation(objShaderProgram, "projection"), 
            1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(objShaderProgram, "view"), 
            1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(objShaderProgram, "model"), 
            1, GL_FALSE, glm::value_ptr(model));
        glBindVertexArray(sqVAO);
        glDrawArrays(GL_TRIANGLES, 0, 36);
              
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &sqVAO);
    glDeleteBuffers(1, &sqVBO);
    glDeleteTextures(1, &texture);
    glDeleteProgram(objShaderProgram);
    glfwTerminate();
    return 0;
}