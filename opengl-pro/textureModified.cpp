#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <cmath>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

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

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    // [SOAL 2] baris asli dikomentari
    // glEnable(GL_DEPTH_TEST);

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
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f,   //Belakang
         0.5f, -0.5f, -0.5f,  1.0f,  0.0f, 
         0.5f,  0.5f, -0.5f,  1.0f,  1.0f, 
         0.5f,  0.5f, -0.5f,  1.0f,  1.0f, 
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f, 
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, 

        // [SOAL 3] UV sisi depan: nilai 1.0f diubah menjadi 2.0f (asli 0.0 - 1.0, sekarang 0.0 - 2.0)
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  //Depan
         0.5f, -0.5f,  0.5f,  2.0f,  0.0f,  
         0.5f,  0.5f,  0.5f,  2.0f,  2.0f,  
         0.5f,  0.5f,  0.5f,  2.0f,  2.0f,  
        -0.5f,  0.5f,  0.5f,  0.0f,  2.0f,  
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
         0.5f,  0.5f,  0.5f,  1.0f,  1.0f,  
        -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  
    };

    unsigned int sqVAO, sqVBO;
    setupVAO(sqVAO, sqVBO, cubeVertices, sizeof(cubeVertices));
    
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    // [SOAL 1] baris asli (GL_LINEAR) dikomentari, diganti GL_NEAREST
    // glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    // glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    int width, height, nrChannels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char *data = stbi_load("texture_kayu.jpg",&width, &height,&nrChannels, 0);
    if(data)
    {
        GLenum format = (nrChannels == 4)? GL_RGBA : GL_RGB;
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, 
            GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    else
        std::cout << "Gagal memuat tekstur" << std::endl;
    stbi_image_free(data);

    while (!glfwWindowShouldClose(window)) {
        processInput(window);

        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        // [SOAL 2] baris asli dikomentari, GL_DEPTH_BUFFER_BIT dihilangkan
        // glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glClear(GL_COLOR_BUFFER_BIT);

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
    glDeleteProgram(objShaderProgram);
    glfwTerminate();
    return 0;
}