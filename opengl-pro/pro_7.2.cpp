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

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

struct Vertex {
    glm::vec3 Position;
    glm::vec2 TexCoords;
    glm::vec3 Normal;
};

class Mesh{
public:
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    unsigned int VAO;

    Mesh(std::vector<Vertex> vertices, std::vector<unsigned int> indices){
        this->vertices = vertices;
        this->indices = indices;
        setupMesh();
    }

    void Draw(unsigned int shaderProgram){
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    void cleanup(){
        glDeleteVertexArrays(1, &VAO);
        glDeleteBuffers(1, &VBO);
        glDeleteBuffers(1, &EBO);
    }

private:
    unsigned int VBO, EBO;
    void setupMesh(){
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);
        glBindVertexArray(VAO);

        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), &vertices[0], GL_STATIC_DRAW);
        
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), 
            &indices[0], GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), 
            (void*)offsetof(Vertex, TexCoords));
        
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), 
            (void*)offsetof(Vertex, Normal));
        
        glBindVertexArray(0);
    }
};

bool loadObj(const char* path, std::vector<Vertex> &out_vert, std::vector<unsigned int> &out_ind){
    std::cout << "Loading Obj File : " << path << "...\n";
    std::vector<glm::vec3> tmp_positions;
    std::vector<glm::vec2> tmp_texcoords;
    std::vector<glm::vec3> tmp_normals;

    std::ifstream file(path);
    if(!file.is_open()){
        std::cout << "Error Loading Obj File : " << path << "!\n";
        return false;
    }
    std::string line;
    unsigned int vertexIdxCount = 0;
    while (std::getline(file, line)){
        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;
        if (prefix == "v"){
            glm::vec3 pos;
            iss >> pos.x >> pos.y >> pos.z;
            tmp_positions.push_back(pos);
        }
        else if (prefix == "vt"){
            glm::vec2 tex;
            iss >> tex.x >> tex.y;
            tmp_texcoords.push_back(tex);
        }
        else if (prefix == "vn"){
            glm::vec3 norm;
            iss >> norm.x >> norm.y >> norm.z;
            tmp_normals.push_back(norm);
        }
        else if (prefix == "f"){
            std::string vertexData[3];
            iss >> vertexData[0] >> vertexData[1] >> vertexData[2];
            
            for (int i=0;i<3;i++)
            {
                std::istringstream viss(vertexData[i]);
                std::string vidStr, vtidStr, vnidStr;

                std::getline(viss, vidStr, '/');
                std::getline(viss, vtidStr, '/');
                std::getline(viss, vnidStr, '/');

                unsigned int vidx = std::stoi(vidStr)-1;
                unsigned int vtidx = std::stoi(vtidStr)-1;
                unsigned int vnidx = std::stoi(vnidStr)-1;

                Vertex vertx;
                vertx.Position = tmp_positions[vidx];
                vertx.TexCoords = tmp_texcoords[vtidx];
                vertx.Normal = tmp_normals[vnidx];

                out_vert.push_back(vertx);
                out_ind.push_back(vertexIdxCount);
                vertexIdxCount++;
            }
        }
    }
    file.close();
    std::cout << "Model berhasil dimuat, Total Vertices: " << out_vert.size() << "\n";
    return true;
}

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
       TexCoord = aTexCoord;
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
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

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

    std::vector<Vertex> objVertices;
    std::vector<unsigned int> objIndices;
    if(!loadObj("horse.obj", objVertices, objIndices)){
        return -1;
    }
    Mesh mdlMesh(objVertices, objIndices);
    
    unsigned int texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int width, height, nrChannels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char *data = stbi_load("natural-wood.jpg",&width, &height,&nrChannels, 0);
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
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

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
        model = glm::scale(model, glm::vec3(0.5f, 0.5f, 0.5f));

        glUniformMatrix4fv(glGetUniformLocation(objShaderProgram, "projection"), 
            1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(objShaderProgram, "view"), 
            1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(objShaderProgram, "model"), 
            1, GL_FALSE, glm::value_ptr(model));
        mdlMesh.Draw(objShaderProgram);
              
        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    mdlMesh.cleanup();
    glDeleteProgram(objShaderProgram);
    glfwTerminate();
    return 0;
}