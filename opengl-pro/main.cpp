#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <vector>
#include <cmath>
#include <queue>
#include <iostream>
#include <algorithm>

const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

// ==========================================
// 1. TIPE DATA & STRUKTUR
// ==========================================
struct Point {
    float x, y, z;
};

struct Color {
    unsigned char r, g, b;
    bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const Color& o) const { return !(*this == o); }
};

enum ToolMode { MODE_DRAW_LINE, MODE_DRAW_CIRCLE, MODE_DRAW_ELLIPSE, MODE_PAINT_BUCKET, MODE_SELECT };

// Model Objek Vektor
struct CanvasShape {
    std::string name;
    std::vector<Point> rawPoints; // Titik rasterisasi manual
    unsigned int vao, vbo;
    
    // Parameter Transformasi 2D
    float posX = 0.0f, posY = 0.0f;
    float rotation = 0.0f;
    float scaleX = 1.0f, scaleY = 1.0f;
    glm::vec4 color = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
};

// State Aplikasi
ToolMode currentTool = MODE_SELECT;
std::vector<CanvasShape> shapes;
int selectedShapeIndex = 0; // Objek yang sedang dipilih untuk ditransformasi

// ==========================================
// 2. PILAR 1: ALGORITMA RASTERISASI MANUAL
// ==========================================

// Bresenham Line (dari sumber Komputer Grafik #3 & #4)
void generateBresenhamLine(int x0, int y0, int x1, int y1, std::vector<Point>& pixels) {
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    while (true) {
        float ndcX = (2.0f * x0) / SCR_WIDTH;
        float ndcY = (2.0f * y0) / SCR_HEIGHT;
        pixels.push_back({ndcX, ndcY, 0.0f});

        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

// Midpoint Circle (dari sumber Komputer Grafik #3)
void generateMidpointCircle(int xc, int yc, int r, std::vector<Point>& pixels) {
    int x = 0, y = r;
    int p = 1 - r;

    auto plot8 = [&](int px, int py) {
        int pts[8][2] = {
            {xc + px, yc + py}, {xc - px, yc + py}, {xc + px, yc - py}, {xc - px, yc - py},
            {xc + py, yc + px}, {xc - py, yc + px}, {xc + py, yc - px}, {xc - py, yc - px}
        };
        for (int i = 0; i < 8; i++) {
            pixels.push_back({ (2.0f * pts[i][0]) / SCR_WIDTH, (2.0f * pts[i][1]) / SCR_HEIGHT, 0.0f });
        }
    };

    plot8(x, y);
    while (x < y) {
        x++;
        if (p < 0) p += 2 * x + 1;
        else { y--; p += 2 * (x - y) + 1; }
        plot8(x, y);
    }
}

// Midpoint Ellipse (dari sumber Komputer Grafik #2)
void generateMidpointEllipse(int xc, int yc, int rx, int ry, std::vector<Point>& pixels) {
    auto plot4 = [&](int px, int py) {
        int pts[4][2] = { {xc + px, yc + py}, {xc - px, yc + py}, {xc + px, yc - py}, {xc - px, yc - py} };
        for (int i = 0; i < 4; i++) {
            pixels.push_back({ (2.0f * pts[i][0]) / SCR_WIDTH, (2.0f * pts[i][1]) / SCR_HEIGHT, 0.0f });
        }
    };

    int x = 0, y = ry;
    float p1 = (ry * ry) - (rx * rx * ry) + (0.25f * rx * rx);
    int dx = 2 * ry * ry * x;
    int dy = 2 * rx * rx * y;

    plot4(x, y);
    while (dx < dy) {
        x++;
        dx += 2 * ry * ry;
        if (p1 < 0) p1 += dx + (ry * ry);
        else { y--; dy -= 2 * rx * rx; p1 += dx - dy + (ry * ry); }
        plot4(x, y);
    }

    float p2 = (ry * ry) * ((x + 0.5f) * (x + 0.5f)) + (rx * rx) * ((y - 1) * (y - 1)) - (rx * rx * ry * ry);
    while (y >= 0) {
        y--;
        dy -= 2 * rx * rx;
        if (p2 > 0) p2 += (rx * rx) - dy;
        else { x++; dx += 2 * ry * ry; p2 += dx - dy + (rx * rx); }
        plot4(x, y);
    }
}

// ==========================================
// 3. PILAR 3: PEWARNAAN (FLOOD-FILL)
// ==========================================
std::vector<unsigned char> canvasBuffer(SCR_WIDTH * SCR_HEIGHT * 3, 30); // Latar belakang gelap

void floodFillCanvas(int startX, int startY, Color fillColor, Color oldColor) {
    if (fillColor == oldColor) return;
    auto getPixel = [](int x, int y) -> Color {
        int idx = (y * SCR_WIDTH + x) * 3;
        return { canvasBuffer[idx], canvasBuffer[idx + 1], canvasBuffer[idx + 2] };
    };
    auto setPixel = [](int x, int y, Color c) {
        int idx = (y * SCR_WIDTH + x) * 3;
        canvasBuffer[idx] = c.r; canvasBuffer[idx + 1] = c.g; canvasBuffer[idx + 2] = c.b;
    };

    if (getPixel(startX, startY) != oldColor) return;

    std::queue<std::pair<int, int>> q;
    q.push({startX, startY});
    setPixel(startX, startY, fillColor);

    int dX[] = {1, -1, 0, 0};
    int dY[] = {0, 0, 1, -1};

    while (!q.empty()) {
        auto [cx, cy] = q.front(); q.pop();
        for (int i = 0; i < 4; i++) {
            int nx = cx + dX[i], ny = cy + dY[i];
            if (nx >= 0 && nx < (int)SCR_WIDTH && ny >= 0 && ny < (int)SCR_HEIGHT) {
                if (getPixel(nx, ny) == oldColor) {
                    setPixel(nx, ny, fillColor);
                    q.push({nx, ny});
                }
            }
        }
    }
}

// Setup VAO VBO Helper
void bindShapeBuffer(CanvasShape& s) {
    glGenVertexArrays(1, &s.vao);
    glGenBuffers(1, &s.vbo);
    glBindVertexArray(s.vao);
    glBindBuffer(GL_ARRAY_BUFFER, s.vbo);
    glBufferData(GL_ARRAY_BUFFER, s.rawPoints.size() * sizeof(Point), s.rawPoints.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Point), (void*)0);
    glEnableVertexAttribArray(0);
}

// ==========================================
// 4. SHADER SOURCE
// ==========================================
const char* vShaderSrc = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 transform;
void main() {
    gl_Position = transform * vec4(aPos, 1.0);
}
)";

const char* fShaderSrc = R"(
#version 330 core
out vec4 FragColor;
uniform vec4 shapeColor;
void main() {
    FragColor = shapeColor;
}
)";

// ==========================================
// 5. INPUT & KONTROL TRANSFORMASI (W/A/S/D, Q/E, Z/X)
// ==========================================
void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    // Ganti objek yang dipilih (Tab / Angka)
    if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS && shapes.size() > 0) selectedShapeIndex = 0;
    if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS && shapes.size() > 1) selectedShapeIndex = 1;

    if (shapes.empty() || selectedShapeIndex >= (int)shapes.size()) return;

    CanvasShape& current = shapes[selectedShapeIndex];

    // Translasi: W/A/S/D
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) current.posX += 0.003f;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) current.posX -= 0.003f;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) current.posY += 0.003f;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) current.posY -= 0.003f;

    // Rotasi: Q/E
    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) current.rotation += 0.5f;
    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) current.rotation -= 0.5f;

    // Skala: Z/X
    if (glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS) {
        current.scaleX += 0.003f;
        current.scaleY += 0.003f;
    }
    if (glfwGetKey(window, GLFW_KEY_X) == GLFW_PRESS) {
        current.scaleX = std::max(0.1f, current.scaleX - 0.003f);
        current.scaleY = std::max(0.1f, current.scaleY - 0.003f);
    }
}

// ==========================================
// 6. MAIN
// ==========================================
int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Mini 2D CAD & Paint Editor", NULL, NULL);
    if (!window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    // Compile Shader
    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vShaderSrc, NULL); glCompileShader(vs);
    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fShaderSrc, NULL); glCompileShader(fs);
    unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs); glAttachShader(prog, fs); glLinkProgram(prog);
    glDeleteShader(vs); glDeleteShader(fs);

    int transformLoc = glGetUniformLocation(prog, "transform");
    int colorLoc = glGetUniformLocation(prog, "shapeColor");

    // Inisialisasi 2 Objek Kompleks Awal (Sebagai demonstrasi default CAD)
    // 1. Objek Gabungan Garis (Poligon Rumah/Panah)
    CanvasShape house;
    house.name = "House_Polygon";
    generateBresenhamLine(-100, -100, 100, -100, house.rawPoints);
    generateBresenhamLine(100, -100, 100, 50, house.rawPoints);
    generateBresenhamLine(100, 50, 0, 150, house.rawPoints);
    generateBresenhamLine(0, 150, -100, 50, house.rawPoints);
    generateBresenhamLine(-100, 50, -100, -100, house.rawPoints);
    house.color = glm::vec4(0.2f, 0.8f, 1.0f, 1.0f);
    bindShapeBuffer(house);
    shapes.push_back(house);

    // 2. Objek Gabungan Lingkaran & Elips (Mobil/Planet Ber-cincin)
    CanvasShape planet;
    planet.name = "Saturn_System";
    generateMidpointCircle(0, 0, 70, planet.rawPoints);
    generateMidpointEllipse(0, 0, 140, 35, planet.rawPoints);
    planet.posX = 0.5f; // Posisikan di sebelah kanan layar
    planet.color = glm::vec4(1.0f, 0.8f, 0.2f, 1.0f);
    bindShapeBuffer(planet);
    shapes.push_back(planet);

    std::cout << "=== Mini 2D CAD Editor Siap! ===\n";
    std::cout << "Tekan [1] untuk memilih Objek 1 (Rumah Poligon)\n";
    std::cout << "Tekan [2] untuk memilih Objek 2 (Sistem Planet Elips)\n";
    std::cout << "Kontrol Objek Terpilih:\n";
    std::cout << " - W/A/S/D : Translasi\n";
    std::cout << " - Q/E     : Rotasi\n";
    std::cout << " - Z/X     : Skala\n";

    glPointSize(3.0f);

    while (!glfwWindowShouldClose(window)) {
        processInput(window);

        glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(prog);

        for (int i = 0; i < (int)shapes.size(); i++) {
            // Transformasi Komposit Wajib: T * R * S
            glm::mat4 model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(shapes[i].posX, shapes[i].posY, 0.0f));
            model = glm::rotate(model, glm::radians(shapes[i].rotation), glm::vec3(0.0f, 0.0f, 1.0f));
            model = glm::scale(model, glm::vec3(shapes[i].scaleX, shapes[i].scaleY, 1.0f));

            glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(model));

            // Sorot warna putih jika sedang dipilih (Selected)
            if (i == selectedShapeIndex) {
                glUniform4f(colorLoc, 1.0f, 1.0f, 1.0f, 1.0f);
            } else {
                glUniform4fv(colorLoc, 1, glm::value_ptr(shapes[i].color));
            }

            glBindVertexArray(shapes[i].vao);
            glDrawArrays(GL_POINTS, 0, shapes[i].rawPoints.size());
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}