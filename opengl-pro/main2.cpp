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

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

// ========================================================
// 1. STRUKTUR DATA & STATE
// ========================================================
struct Point
{
    float x, y, z;
};

struct Color
{
    unsigned char r, g, b;
    bool operator==(const Color &o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const Color &o) const { return !(*this == o); }
};

const Color COLOR_BG = {25, 25, 25};
const Color COLOR_BORDER = {255, 255, 255};
const Color COLOR_FLOOD = {255, 50, 150};

enum ToolMode
{
    MODE_SELECT,
    MODE_DRAW_LINE,
    MODE_DRAW_CIRCLE,
    MODE_DRAW_ELLIPSE,
    MODE_PAINT_BUCKET
};

struct CanvasShape
{
    std::string name;
    std::vector<Point> rawPoints;
    unsigned int vao = 0, vbo = 0;

    // Transformasi 2D
    float posX = 0.0f, posY = 0.0f;
    float rotation = 0.0f;
    float scaleX = 1.0f, scaleY = 1.0f;
    glm::vec4 color = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
};

// Global App States
ToolMode currentTool = MODE_SELECT;
std::vector<CanvasShape> shapes;
int selectedShapeIndex = 0;

// Mouse Caching
bool isFirstClick = true;
int firstClickX = 0, firstClickY = 0;

// Pixel Buffer untuk Area Filling (Pilar 3)
std::vector<unsigned char> pixelBuff(SCR_WIDTH * SCR_HEIGHT * 3, 25);

// ========================================================
// 2. BUFFER & PIXEL MANIPULATION (DARI SUMBER #1)
// ========================================================
void setPixel(int x, int y, Color color)
{
    if (x >= 0 && x < static_cast<int>(SCR_WIDTH) && y >= 0 && y < static_cast<int>(SCR_HEIGHT))
    {
        int idx = (y * SCR_WIDTH + x) * 3;
        pixelBuff[idx + 0] = color.r;
        pixelBuff[idx + 1] = color.g;
        pixelBuff[idx + 2] = color.b;
    }
}

Color getPixel(int x, int y)
{
    if (x >= 0 && x < static_cast<int>(SCR_WIDTH) && y >= 0 && y < static_cast<int>(SCR_HEIGHT))
    {
        int idx = (y * SCR_WIDTH + x) * 3;
        return {pixelBuff[idx + 0], pixelBuff[idx + 1], pixelBuff[idx + 2]};
    }
    return COLOR_BG;
}

// Algoritma Flood Fill (Pilar 3)
void floodFillCanvas(int seedX, int seedY, Color fillColor, Color oldColor)
{
    if (fillColor == oldColor || getPixel(seedX, seedY) != oldColor)
        return;

    std::queue<std::pair<int, int>> q;
    setPixel(seedX, seedY, fillColor);
    q.push({seedX, seedY});

    int dx[] = {1, -1, 0, 0};
    int dy[] = {0, 0, 1, -1};

    while (!q.empty())
    {
        auto [cx, cy] = q.front();
        q.pop();

        for (int i = 0; i < 4; i++)
        {
            int nx = cx + dx[i];
            int ny = cy + dy[i];
            if (nx >= 0 && nx < static_cast<int>(SCR_WIDTH) && ny >= 0 && ny < static_cast<int>(SCR_HEIGHT))
            {
                if (getPixel(nx, ny) == oldColor)
                {
                    setPixel(nx, ny, fillColor);
                    q.push({nx, ny});
                }
            }
        }
    }
}

// ========================================================
// 3. PILAR 1: ALGORITMA RASTERISASI MANUAL
// ========================================================

// Bresenham Line (dari sumber Komputer Grafik #3 & #4)
void generateBresenhamLine(int x0, int y0, int x1, int y1, std::vector<Point> &pixels)
{
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    while (true)
    {
        float ndcX = (2.0f * x0) / SCR_WIDTH - 1.0f;
        float ndcY = (2.0f * y0) / SCR_HEIGHT - 1.0f;
        pixels.push_back({ndcX, ndcY, 0.0f});

        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 > -dy)
        {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

// Midpoint Circle (dari sumber Komputer Grafik #2 & #3)
void generateCircle(int xc, int yc, int r, std::vector<Point> &pixels)
{
    int x = 0, y = r;
    int p = 3 - 2 * r;

    auto plot8Way = [&](int cx, int cy, int px, int py)
    {
        int points[8][2] = {
            {cx + px, cy + py}, {cx - px, cy + py}, {cx + px, cy - py}, {cx - px, cy - py}, {cx + py, cy + px}, {cx - py, cy + px}, {cx + py, cy - px}, {cx - py, cy - px}};
        for (int i = 0; i < 8; i++)
        {
            float ndcX = (2.0f * points[i][0]) / SCR_WIDTH - 1.0f;
            float ndcY = (2.0f * points[i][1]) / SCR_HEIGHT - 1.0f;
            pixels.push_back({ndcX, ndcY, 0.0f});
        }
    };

    plot8Way(xc, yc, x, y);
    while (x <= y)
    {
        if (p < 0)
            p += 4 * x + 6;
        else
        {
            p += 4 * (x - y) + 10;
            y--;
        }
        x++;
        plot8Way(xc, yc, x, y);
    }
}

// Midpoint Ellipse (dari sumber Komputer Grafik #2)
void generateEllipse(int xc, int yc, int rx, int ry, std::vector<Point> &pixels)
{
    auto addFourWay = [&](int cx, int cy, int px, int py)
    {
        int pt[4][2] = {{cx + px, cy + py}, {cx - px, cy + py}, {cx + px, cy - py}, {cx - px, cy - py}};
        for (int i = 0; i < 4; i++)
        {
            float ndcX = (2.0f * pt[i][0]) / SCR_WIDTH - 1.0f;
            float ndcY = (2.0f * pt[i][1]) / SCR_HEIGHT - 1.0f;
            pixels.push_back({ndcX, ndcY, 0.0f});
        }
    };

    int x = 0, y = ry;
    float p1 = (ry * ry) - (rx * rx * ry) + (0.25f * rx * rx);
    int dx = 2 * ry * ry * x;
    int dy = 2 * rx * rx * y;

    addFourWay(xc, yc, x, y);
    while (dx < dy)
    {
        x++;
        dx += 2 * ry * ry;
        if (p1 < 0)
            p1 += dx + (ry * ry);
        else
        {
            y--;
            dy -= 2 * rx * rx;
            p1 += dx - dy + (ry * ry);
        }
        addFourWay(xc, yc, x, y);
    }

    float p2 = (ry * ry) * ((x + 0.5f) * (x + 0.5f)) + (rx * rx) * ((y - 1) * (y - 1)) - (rx * rx * ry * ry);
    while (y >= 0)
    {
        y--;
        dy -= 2 * rx * rx;
        if (p2 > 0)
            p2 += (rx * rx) - dy;
        else
        {
            x++;
            dx += 2 * ry * ry;
            p2 += dx - dy + (rx * rx);
        }
        addFourWay(xc, yc, x, y);
    }
}

// Helper Setup VAO/VBO untuk Shape
void setupShapeVAO(CanvasShape &s)
{
    if (s.vao == 0)
    {
        glGenVertexArrays(1, &s.vao);
        glGenBuffers(1, &s.vbo);
    }
    glBindVertexArray(s.vao);
    glBindBuffer(GL_ARRAY_BUFFER, s.vbo);
    glBufferData(GL_ARRAY_BUFFER, s.rawPoints.size() * sizeof(Point), s.rawPoints.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Point), (void *)0);
    glEnableVertexAttribArray(0);
}

// ========================================================
// 4. MOUSE CALLBACK (INTERAKSI MENGGAMBAR & PAINT BUCKET)
// ========================================================
void mouse_button_callback(GLFWwindow *window, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS)
    {
        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        int px = static_cast<int>(mx);
        int py = static_cast<int>(SCR_HEIGHT - my); // Balik sumbu Y ke OpenGL frame

        // Mode Paint Bucket (Flood Fill)
        if (currentTool == MODE_PAINT_BUCKET)
        {
            floodFillCanvas(px, py, COLOR_FLOOD, getPixel(px, py));
            std::cout << "[Paint Bucket] Flood Fill diterapkan pada (" << px << ", " << py << ")\n";
            return;
        }

        // Mode Menggambar Bentuk Baru
        if (currentTool == MODE_DRAW_LINE || currentTool == MODE_DRAW_CIRCLE || currentTool == MODE_DRAW_ELLIPSE)
        {
            if (isFirstClick)
            {
                firstClickX = px;
                firstClickY = py;
                isFirstClick = false;
                std::cout << "[Draw] Titik pertama di (" << px << ", " << py << ")\n";
            }
            else
            {
                CanvasShape newShape;
                if (currentTool == MODE_DRAW_LINE)
                {
                    newShape.name = "Custom_Line";
                    generateBresenhamLine(firstClickX, firstClickY, px, py, newShape.rawPoints);
                }
                else if (currentTool == MODE_DRAW_CIRCLE)
                {
                    newShape.name = "Custom_Circle";
                    int r = static_cast<int>(std::sqrt(std::pow(px - firstClickX, 2) + std::pow(py - firstClickY, 2)));
                    generateCircle(firstClickX, firstClickY, r, newShape.rawPoints);
                }
                else if (currentTool == MODE_DRAW_ELLIPSE)
                {
                    newShape.name = "Custom_Ellipse";
                    int rx = std::abs(px - firstClickX);
                    int ry = std::abs(py - firstClickY);
                    generateEllipse(firstClickX, firstClickY, rx, ry, newShape.rawPoints);
                }
                newShape.color = glm::vec4(0.0f, 1.0f, 0.5f, 1.0f);
                setupShapeVAO(newShape);
                shapes.push_back(newShape);
                selectedShapeIndex = shapes.size() - 1;

                std::cout << "[Draw] Objek selesai digambar! Jumlah titik: " << newShape.rawPoints.size() << "\n";
                isFirstClick = true; // Reset untuk gambar berikutnya
            }
        }
    }
}

// ========================================================
// 5. INPUT KEYBOARD (TRANSFORMASI & PEMILIHAN TOOL)
// ========================================================
void processInput(GLFWwindow *window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    // Ganti Mode Tool
    if (glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS)
    {
        currentTool = MODE_SELECT;
        std::cout << "Mode: SELECT & TRANSFORM\n";
    }
    if (glfwGetKey(window, GLFW_KEY_F2) == GLFW_PRESS)
    {
        currentTool = MODE_DRAW_LINE;
        isFirstClick = true;
        std::cout << "Mode: DRAW LINE\n";
    }
    if (glfwGetKey(window, GLFW_KEY_F3) == GLFW_PRESS)
    {
        currentTool = MODE_DRAW_CIRCLE;
        isFirstClick = true;
        std::cout << "Mode: DRAW CIRCLE\n";
    }
    if (glfwGetKey(window, GLFW_KEY_F4) == GLFW_PRESS)
    {
        currentTool = MODE_DRAW_ELLIPSE;
        isFirstClick = true;
        std::cout << "Mode: DRAW ELLIPSE\n";
    }
    if (glfwGetKey(window, GLFW_KEY_F5) == GLFW_PRESS)
    {
        currentTool = MODE_PAINT_BUCKET;
        std::cout << "Mode: PAINT BUCKET (FLOOD-FILL)\n";
    }

    // Memilih objek berdasarkan angka [1] dan [2]
    if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS && shapes.size() > 0)
        selectedShapeIndex = 0;
    if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS && shapes.size() > 1)
        selectedShapeIndex = 1;

    if (shapes.empty() || selectedShapeIndex >= static_cast<int>(shapes.size()))
        return;

    CanvasShape &cur = shapes[selectedShapeIndex];

    // Pilar 2: Transformasi W/A/S/D (Translasi)
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        cur.posX += 0.002f;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        cur.posX -= 0.002f;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        cur.posY += 0.002f;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        cur.posY -= 0.002f;

    // Pilar 2: Rotasi Q/E
    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
        cur.rotation += 0.4f;
    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
        cur.rotation -= 0.4f;

    // Pilar 2: Skala Z/X
    if (glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS)
    {
        cur.scaleX += 0.002f;
        cur.scaleY += 0.002f;
    }
    if (glfwGetKey(window, GLFW_KEY_X) == GLFW_PRESS)
    {
        cur.scaleX = std::max(0.1f, cur.scaleX - 0.002f);
        cur.scaleY = std::max(0.1f, cur.scaleY - 0.002f);
    }
}

// Shader Source
const char *vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 transform;
void main() {
    gl_Position = transform * vec4(aPos, 1.0);
}
)";

const char *fragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;
uniform vec4 shapeColor;
void main() {
    FragColor = shapeColor;
}
)";

// ========================================================
// 6. MAIN FUNCTION
// ========================================================
int main()
{
    if (!glfwInit())
        return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow *window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Mini 2D CAD & Vector Paint Editor", NULL, NULL);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    glfwSetMouseButtonCallback(window, mouse_button_callback);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
        return -1;

    // Kompilasi Shader
    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertexShaderSource, NULL);
    glCompileShader(vs);
    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragmentShaderSource, NULL);
    glCompileShader(fs);
    unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    int transformLoc = glGetUniformLocation(prog, "transform");
    int colorLoc = glGetUniformLocation(prog, "shapeColor");

    // =====================================================
    // INISIALISASI 2 OBJEK KOMPLEKS WAJIB
    // =====================================================
    // Objek 1: Poligon Rumah/Bangunan (Gabungan Garis Bresenham)
    CanvasShape house;
    house.name = "Objek_1_Rumah";
    generateBresenhamLine(300, 200, 500, 200, house.rawPoints);
    generateBresenhamLine(500, 200, 500, 350, house.rawPoints);
    generateBresenhamLine(500, 350, 400, 450, house.rawPoints);
    generateBresenhamLine(400, 450, 300, 350, house.rawPoints);
    generateBresenhamLine(300, 350, 300, 200, house.rawPoints);
    house.color = glm::vec4(0.2f, 0.9f, 1.0f, 1.0f);
    setupShapeVAO(house);
    shapes.push_back(house);

    // Objek 2: Sistem Planet Ber-cincin (Gabungan Midpoint Circle & Ellipse)
    CanvasShape saturn;
    saturn.name = "Objek_2_Saturnus";
    generateCircle(200, 450, 45, saturn.rawPoints);
    generateEllipse(200, 450, 90, 25, saturn.rawPoints);
    saturn.color = glm::vec4(1.0f, 0.75f, 0.2f, 1.0f);
    setupShapeVAO(saturn);
    shapes.push_back(saturn);

    std::cout << "========================================================\n";
    std::cout << "         MINI 2D CAD & VECTOR PAINT EDITOR              \n";
    std::cout << "========================================================\n";
    std::cout << " Pilihan Tool Mode:\n";
    std::cout << "  [F1] Mode Select & Transform (Pilih Objek)\n";
    std::cout << "  [F2] Mode Draw Line (2x Klik Mouse)\n";
    std::cout << "  [F3] Mode Draw Circle (2x Klik Mouse)\n";
    std::cout << "  [F4] Mode Draw Ellipse (2x Klik Mouse)\n";
    std::cout << "  [F5] Mode Paint Bucket (Flood-Fill)\n";
    std::cout << " -------------------------------------------------------\n";
    std::cout << " Kontrol Transformasi (Pilar 2):\n";
    std::cout << "  [1] / [2] : Pilih Objek Aktif\n";
    std::cout << "  W / A / S / D : Translasi (Geser)\n";
    std::cout << "  Q / E         : Rotasi\n";
    std::cout << "  Z / X         : Skala (Perbesar/Perkecil)\n";
    std::cout << "========================================================\n\n";

    glPointSize(3.0f);

    while (!glfwWindowShouldClose(window))
    {
        processInput(window);

        glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(prog);

        for (int i = 0; i < static_cast<int>(shapes.size()); i++)
        {
            // Transformasi Komposit Wajib: Total = T * R * S
            glm::mat4 model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(shapes[i].posX, shapes[i].posY, 0.0f));
            model = glm::rotate(model, glm::radians(shapes[i].rotation), glm::vec3(0.0f, 0.0f, 1.0f));
            model = glm::scale(model, glm::vec3(shapes[i].scaleX, shapes[i].scaleY, 1.0f));

            glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(model));

            // Jika objek sedang dipilih, beri warna putih terang sebagai highlight
            if (i == selectedShapeIndex)
            {
                glUniform4f(colorLoc, 1.0f, 1.0f, 1.0f, 1.0f);
            }
            else
            {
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