#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <cmath>
#include <thread>
#include <chrono>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>

const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

bool useTimebased = true;
bool simulateLag = false;
bool vsyncEnabled = true;

const char *vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;
    layout (location = 1) in vec3 aColor;

    out vec3 outColor;
    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    void main()
    {
       gl_Position = projection * view * model * vec4(aPos, 1.0);
       outColor = aColor;
    }
)";

const char *fragmentShaderSource = R"(
    #version 330 core
    out vec4 FragColor;
    in vec3 outColor;
 
    void main()
    {
        FragColor = vec4(outColor, 1.0);
    }
)";


void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void processInput(GLFWwindow *window, int key, int scancode, int action, int mods) {
    if (action == GLFW_PRESS){
        if (key == GLFW_KEY_ESCAPE)
            glfwSetWindowShouldClose(window, true);
        else if (key == GLFW_KEY_T){
            useTimebased = !useTimebased;
            std::cout << "Mode Animasi: " << (useTimebased ? "Time Based" : "Frame Based") << "\n";
        }
        else if (key == GLFW_KEY_L){
            simulateLag = !simulateLag;
            std::cout << "Simulasi GPU Lambat: " << (simulateLag ? "Aktif" : "Mati") << "\n";
        }
        else if (key == GLFW_KEY_V){
            vsyncEnabled = !vsyncEnabled;
            glfwSwapInterval(vsyncEnabled ? 1:0);
            std::cout << "V-SYNC: " << (vsyncEnabled ? "On" : "Off") << "\n";
        }
    }   
}

void setupVAO(unsigned int& vao, unsigned int& vbo, const float* vertices, size_t sizeByte) {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeByte, vertices, GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
}

int main() {
    if (!glfwInit()) return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Model Loading Obj", NULL, NULL);
    if (!window) {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetKeyCallback(window, processInput);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    glEnable(GL_DEPTH_TEST);

    unsigned int objVertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(objVertexShader, 1, &vertexShaderSource, NULL);
    glCompileShader(objVertexShader);
    unsigned int objFragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(objFragmentShader, 1, &fragmentShaderSource, NULL);
    glCompileShader(objFragmentShader);
    unsigned int objShaderProgram = glCreateProgram();
    glAttachShader(objShaderProgram, objVertexShader);
    glAttachShader(objShaderProgram, objFragmentShader);
    glLinkProgram(objShaderProgram);
    glDeleteShader(objShaderProgram);
    glDeleteShader(objFragmentShader);
   
    float cubeVertices[] = {
        -0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f, 
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
         0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
         0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
        -0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
        -0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,

        -0.5f, -0.5f,  0.5f,  0.0f,  1.0f,  0.0f, 
         0.5f, -0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
         0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
        -0.5f, -0.5f,  0.5f,  0.0f,  1.0f,  0.0f,

        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f, 
        -0.5f,  0.5f, -0.5f,  0.0f,  0.0f,  1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f,  1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f,  1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,

         0.5f,  0.5f,  0.5f,  1.0f,  1.0f,  0.0f, 
         0.5f,  0.5f, -0.5f,  1.0f,  1.0f,  0.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  1.0f,  0.0f,
         0.5f, -0.5f, -0.5f,  1.0f,  1.0f,  0.0f,
         0.5f, -0.5f,  0.5f,  1.0f,  1.0f,  0.0f,
         0.5f,  0.5f,  0.5f,  1.0f,  1.0f,  0.0f,

        -0.5f, -0.5f, -0.5f,  0.0f,  1.0f,  1.0f, 
         0.5f, -0.5f, -0.5f,  0.0f,  1.0f,  1.0f,
         0.5f, -0.5f,  0.5f,  0.0f,  1.0f,  1.0f,
         0.5f, -0.5f,  0.5f,  0.0f,  1.0f,  1.0f,
        -0.5f, -0.5f,  0.5f,  0.0f,  1.0f,  1.0f,
        -0.5f, -0.5f, -0.5f,  0.0f,  1.0f,  1.0f,

        -0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  1.0f, 
         0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  1.0f,
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  1.0f,
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  1.0f,
        -0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  1.0f,
        -0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  1.0f,
    };

    unsigned int sqVAO, sqVBO;
    setupVAO(sqVAO, sqVBO, cubeVertices, sizeof(cubeVertices));

    float deltaTime = 0.0f;
    float lastFrame = 0.0f;

    float posX = 0.0f;
    float moveSpeed = 1.5f;
    float rotAngle = 0.0f;
    float rotSpeed = 90.0f;
    float pulseTimer = 0.0f;

    std::cout << "===== Kontrol =====\n";
    std::cout << "[T]   Time / Frame Based]\n";
    std::cout << "[L]   Simulasi GPU Lambat\n";
    std::cout << "[V]   V-SYNC]\n";
    std::cout << "[ESC] Keluar]\n";

    while (!glfwWindowShouldClose(window)) {
        float currFrame = static_cast<float>(glfwGetTime());
        deltaTime = currFrame - lastFrame;
        lastFrame = currFrame;

        if (deltaTime >0.1f) deltaTime = 0.1f;
        if (simulateLag) std::this_thread::sleep_for(std::chrono::milliseconds(50));

        if (useTimebased){
            std::cout << "deltaTime : " << deltaTime << std::endl;
            posX += moveSpeed * deltaTime;
            rotAngle += rotSpeed * deltaTime;
            pulseTimer += 3.0f * deltaTime;
        }
        else{
            posX += moveSpeed * 0.0166f;
            rotAngle += rotSpeed * 0.0166f;
            pulseTimer += 3.0f * 0.0166f;
        }

        if (posX > 2.0f){
            posX = 2.0f;
            moveSpeed = -std::abs(moveSpeed);
        }
        else if(posX < -2.0f){
            posX = -2.0f;
            moveSpeed = std::abs(moveSpeed);
        }

        float currScale = 0.8f + 0.25f * std::sin(pulseTimer);

        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);  
        glUseProgram(objShaderProgram);

        float aspect = static_cast<float>(SCR_WIDTH) / static_cast<float>(SCR_HEIGHT);
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), aspect, 0.1f, 100.f);
        glm::mat4 view = glm::mat4(1.0f);
        view = glm::translate(view, glm::vec3(0.0f, 0.0f, -6.0f));

        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(posX, 0.0f, 0.0f));
        model = glm::rotate(model, glm::radians(rotAngle), glm::vec3(0.5f, 1.0f, 0.0f));
        model = glm::scale(model, glm::vec3(currScale,currScale,currScale));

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
    glDeleteProgram(objShaderProgram);
    glfwTerminate();
    return 0;
}