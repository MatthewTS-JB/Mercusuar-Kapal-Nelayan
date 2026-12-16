// KELOMPOK 1_PROJECT UAS KOMPUTER GRAFIK MERCUSUAR & KAPAL NELAYAN


#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

// VARIABEL GLOBAL
const unsigned int SCR_WIDTH  = 1024;
const unsigned int SCR_HEIGHT = 720;
unsigned int curWidth  = SCR_WIDTH;
unsigned int curHeight = SCR_HEIGHT;

// KAMERA & PROYEKSI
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

// TIMING DASAR KAMERA
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// CETAKAN OBJEK 3D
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

// SHADER DASAR
const char* vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;
    layout (location = 1) in vec2 aTexCoord;
    layout (location = 2) in vec3 aNormal;

    out vec3 Normal;
    out vec2 TexCoord;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    void main() {
        Normal = mat3(transpose(inverse(model))) * aNormal;
        TexCoord = aTexCoord;
        gl_Position = projection * view * model * vec4(aPos, 1.0);
    }
)";

const char* fragmentShaderSource = R"(
    #version 330 core
    out vec4 FragColor;

    in vec3 Normal;
    in vec2 TexCoord;

    uniform vec3 objectColor;

    void main() {
        vec3 norm = normalize(Normal);
        float shade = 0.55 + 0.45 * max(dot(norm, normalize(vec3(0.4, 1.0, 0.3))), 0.0);
        FragColor = vec4(objectColor * shade, 1.0);
    }
)";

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

void drawObject(unsigned int shaderProgram, const Mesh& mesh, const glm::mat4& model, const glm::vec3& color) {
    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(glGetUniformLocation(shaderProgram, "objectColor"), 1, glm::value_ptr(color));
    mesh.Draw();
}

// INPUT MOUSE & KEYBOARD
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
}

int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Kelompok 1 - Mercusuar & Kapal Nelayan", NULL, NULL);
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

    glDeleteShader(objVertexShader);
    glDeleteShader(objFragmentShader);

    Mesh unitCube  = createCubeMesh(1.0f);
    Mesh oceanQuad = createQuadMesh(14.0f, 14.0f);

    std::cout << "\n===== KONTROL TAHAP 1 =====\n";
    std::cout << "  [W/A/S/D]    Navigasi Kamera\n";
    std::cout << "  [Mouse]      Orientasi Kamera\n";
    std::cout << "  [Scroll / []] Zoom (FOV)\n";
    std::cout << "  [P]          Toggle Perspective / Orthographic\n";
    std::cout << "  [T]          Lepas/Kunci Kursor Mouse\n";
    std::cout << "  [R]          Reset Kamera\n";
    std::cout << "  [ESC]        Keluar\n\n";

    while (!glfwWindowShouldClose(window)) {
        float currFrame = static_cast<float>(glfwGetTime());
        deltaTime = currFrame - lastFrame;
        lastFrame = currFrame;

        processInput(window);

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

        glm::mat4 model;

        // AIR LAUT (warna dasar dulu sebelum tekstur)
        model = glm::mat4(1.0f);
        model = glm::rotate(model, glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        model = glm::scale(model, glm::vec3(20.0f, 20.0f, 1.0f));
        drawObject(objShaderProgram, oceanQuad, model, glm::vec3(0.10f, 0.28f, 0.48f));

        // PULAU MERCUSUAR
        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.5f, 0.10f, -1.5f));
        model = glm::scale(model, glm::vec3(3.2f, 0.25f, 3.0f));
        drawObject(objShaderProgram, unitCube, model, glm::vec3(0.45f, 0.42f, 0.34f));

        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.5f, 0.28f, -1.5f));
        model = glm::scale(model, glm::vec3(2.2f, 0.18f, 2.2f));
        drawObject(objShaderProgram, unitCube, model, glm::vec3(0.32f, 0.46f, 0.28f));

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    unitCube.cleanup();
    oceanQuad.cleanup();
    glDeleteProgram(objShaderProgram);

    glfwTerminate();
    return 0;
}