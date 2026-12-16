// KELOMPOK 1_PROJECT UAS KOMPUTER GRAFIK MERCUSUAR & KAPAL NELAYAN

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <cmath>
#include <algorithm>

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

// SHADER DASAR (Untuk uji 3D Coordinate Systems & Depth Space)
const char* vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    void main() {
        gl_Position = projection * view * model * vec4(aPos, 1.0);
    }
)";

const char* fragmentShaderSource = R"(
    #version 330 core
    out vec4 FragColor;
    uniform vec3 objectColor;

    void main() {
        FragColor = vec4(objectColor, 1.0);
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

void createPlaceholderCube(unsigned int& VAO, unsigned int& VBO) {
    float vertices[] = {
        -0.5f, -0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0.5f, -0.5f, -0.5f,
         0.5f,  0.5f, -0.5f, -0.5f, -0.5f, -0.5f, -0.5f,  0.5f, -0.5f,
        -0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0.5f,  0.5f,  0.5f,  0.5f,
         0.5f,  0.5f,  0.5f, -0.5f,  0.5f,  0.5f, -0.5f, -0.5f,  0.5f,
        -0.5f,  0.5f,  0.5f, -0.5f,  0.5f, -0.5f, -0.5f, -0.5f, -0.5f,
        -0.5f, -0.5f, -0.5f, -0.5f, -0.5f,  0.5f, -0.5f,  0.5f,  0.5f,
         0.5f,  0.5f,  0.5f,  0.5f, -0.5f, -0.5f,  0.5f,  0.5f, -0.5f,
         0.5f, -0.5f, -0.5f,  0.5f,  0.5f,  0.5f,  0.5f, -0.5f,  0.5f,
        -0.5f, -0.5f, -0.5f,  0.5f, -0.5f, -0.5f,  0.5f, -0.5f,  0.5f,
         0.5f, -0.5f,  0.5f, -0.5f, -0.5f,  0.5f, -0.5f, -0.5f, -0.5f,
        -0.5f,  0.5f, -0.5f,  0.5f,  0.5f,  0.5f,  0.5f,  0.5f, -0.5f,
         0.5f,  0.5f,  0.5f, -0.5f,  0.5f, -0.5f, -0.5f,  0.5f,  0.5f
    };
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glBindVertexArray(0);
}

void drawPlaceholder(unsigned int shaderProgram, unsigned int VAO, const glm::mat4& model, const glm::vec3& color) {
    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(glGetUniformLocation(shaderProgram, "objectColor"), 1, glm::value_ptr(color));
    glBindVertexArray(VAO);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);
}

// INTERACTIVE CAMERA & PROJECTION INPUT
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
    const float fixedStep = 0.016f;
    float cameraSpeed = 4.2f * fixedStep;
    glm::vec3 cameraRight = glm::normalize(glm::cross(cameraFront, cameraUp));

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) cameraPos += cameraSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) cameraPos -= cameraSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) cameraPos -= cameraSpeed * cameraRight;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) cameraPos += cameraSpeed * cameraRight;

    if (glfwGetKey(window, GLFW_KEY_LEFT_BRACKET) == GLFW_PRESS)  fov = std::min(75.0f, fov + 30.0f * fixedStep);
    if (glfwGetKey(window, GLFW_KEY_RIGHT_BRACKET) == GLFW_PRESS) fov = std::max(15.0f, fov - 30.0f * fixedStep);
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
    glEnable(GL_DEPTH_TEST); // Depth Space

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

    unsigned int cubeVAO = 0, cubeVBO = 0;
    createPlaceholderCube(cubeVAO, cubeVBO);

    while (!glfwWindowShouldClose(window)) {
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

        // Uji 3D Coordinate Systems & Depth Space dengan blok placeholder
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.0f, -0.05f, 0.0f));
        model = glm::scale(model, glm::vec3(20.0f, 0.1f, 20.0f));
        drawPlaceholder(objShaderProgram, cubeVAO, model, glm::vec3(0.08f, 0.25f, 0.45f));

        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.5f, 0.10f, -1.5f));
        model = glm::scale(model, glm::vec3(3.2f, 0.25f, 3.0f));
        drawPlaceholder(objShaderProgram, cubeVAO, model, glm::vec3(0.45f, 0.42f, 0.34f));

        model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(-1.5f, 1.5f, -1.5f));
        model = glm::scale(model, glm::vec3(0.7f, 2.5f, 0.7f));
        drawPlaceholder(objShaderProgram, cubeVAO, model, glm::vec3(0.85f, 0.85f, 0.85f));

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &cubeVAO);
    glDeleteBuffers(1, &cubeVBO);
    glDeleteProgram(objShaderProgram);

    glfwTerminate();
    return 0;
}