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

const Color COLOR_BG = {30, 30, 35};
const Color COLOR_BORDER = {240, 240, 240};
const Color COLOR_FLOOD_1 = {255, 50, 150}; // Pink Magenta
const Color COLOR_FLOOD_2 = {0, 200, 255};  // Cyan

enum ToolMode
{
    MODE_SELECT_TRANSFORM,
    MODE_PAINT_BUCKET
};

struct CanvasShape
{
    std::string name;
    std::vector<Point> rawPoints;
    unsigned int vao = 0, vbo = 0;

    // Transformasi Komposit 2D: Translasi, Rotasi, Skala
    float posX = 0.0f, posY = 0.0f;
    float rotation = 0.0f;
    float scaleX = 1.0f, scaleY = 1.0f;
    glm::vec4 color = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
};

// Global App States
ToolMode currentTool = MODE_SELECT_TRANSFORM;
std::vector<CanvasShape> shapes;
int selectedShapeIndex = 0;

// Pixel Buffer untuk Area Filling Kanvas
std::vector<unsigned char> pixelBuff(SCR_WIDTH * SCR_HEIGHT * 3, 30);
unsigned int canvasTexture;

// ========================================================
// 2. BUFFER PIKSEL KANVAS & FLOOD FILL (PILAR 3)
// ========================================================
void setPixel(int x, int y, Color c)
{
    if (x >= 0 && x < static_cast<int>(SCR_WIDTH) && y >= 0 && y < static_cast<int>(SCR_HEIGHT))
    {
        int idx = (y * SCR_WIDTH + x) * 3;
        pixelBuff[idx + 0] = c.r;
        pixelBuff[idx + 1] = c.g;
        pixelBuff[idx + 2] = c.b;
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

// Algoritma Flood Fill Berbasis Antrean (Queue)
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
// 3. RASTERISASI MANUAL (PILAR 1)
// ========================================================

// Garis Bresenham (Menulis piksel kanvas & titik lokal vektor)
void rasterBresenhamLine(int x0, int y0, int x1, int y1, Color c, std::vector<Point> *localPts = nullptr)
{
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    while (true)
    {
        setPixel(x0, y0, c);
        if (localPts)
        {
            float ndcX = (2.0f * x0) / SCR_WIDTH;
            float ndcY = (2.0f * y0) / SCR_HEIGHT;
            localPts->push_back({ndcX, ndcY, 0.0f});
        }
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

// Midpoint Circle
void rasterMidpointCircle(int xc, int yc, int r, Color c, std::vector<Point> *localPts = nullptr)
{
    int x = 0, y = r;
    int p = 3 - 2 * r;

    auto plot8Way = [&](int px, int py)
    {
        int pts[8][2] = {
            {xc + px, yc + py}, {xc - px, yc + py}, {xc + px, yc - py}, {xc - px, yc - py}, {xc + py, yc + px}, {xc - py, yc + px}, {xc + py, yc - px}, {xc - py, yc - px}};
        for (int i = 0; i < 8; i++)
        {
            setPixel(pts[i][0], pts[i][1], c);
            if (localPts)
            {
                float ndcX = (2.0f * pts[i][0]) / SCR_WIDTH;
                float ndcY = (2.0f * pts[i][1]) / SCR_HEIGHT;
                localPts->push_back({ndcX, ndcY, 0.0f});
            }
        }
    };

    plot8Way(x, y);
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
        plot8Way(x, y);
    }
}

// Midpoint Ellipse
void rasterMidpointEllipse(int xc, int yc, int rx, int ry, Color c, std::vector<Point> *localPts = nullptr)
{
    auto plot4Way = [&](int px, int py)
    {
        int pts[4][2] = {
            {xc + px, yc + py}, {xc - px, yc + py}, {xc + px, yc - py}, {xc - px, yc - py}};
        for (int i = 0; i < 4; i++)
        {
            setPixel(pts[i][0], pts[i][1], c);
            if (localPts)
            {
                float ndcX = (2.0f * pts[i][0]) / SCR_WIDTH;
                float ndcY = (2.0f * pts[i][1]) / SCR_HEIGHT;
                localPts->push_back({ndcX, ndcY, 0.0f});
            }
        }
    };

    int x = 0, y = ry;
    float p1 = (ry * ry) - (rx * rx * ry) + (0.25f * rx * rx);
    int dx = 2 * ry * ry * x;
    int dy = 2 * rx * rx * y;

    plot4Way(x, y);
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
        plot4Way(x, y);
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
        plot4Way(x, y);
    }
}

// Helper Setup VAO/VBO untuk Objek Vektor
void setupShapeBuffers(CanvasShape &s)
{
    glGenVertexArrays(1, &s.vao);
    glGenBuffers(1, &s.vbo);
    glBindVertexArray(s.vao);
    glBindBuffer(GL_ARRAY_BUFFER, s.vbo);
    glBufferData(GL_ARRAY_BUFFER, s.rawPoints.size() * sizeof(Point), s.rawPoints.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Point), (void *)0);
    glEnableVertexAttribArray(0);
}

// ========================================================
// 4. SHADER PROGRAMS
// ========================================================
// Shader Kanvas Tekstur (Menampilkan hasil Paint Bucket Flood Fill)
const char *texVS = R"(
#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aTexCoord;
out vec2 TexCoord;
void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
    TexCoord = aTexCoord;
}
)";

const char *texFS = R"(
#version 330 core
out vec4 FragColor;
in vec2 TexCoord;
uniform sampler2D canvasTexture;
void main() {
    FragColor = texture(canvasTexture, TexCoord);
}
)";

// Shader Objek Vektor (Transformasi Komposit 2D)
const char *vectorVS = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 transform;
void main() {
    gl_Position = transform * vec4(aPos, 1.0);
}
)";

const char *vectorFS = R"(
#version 330 core
out vec4 FragColor;
uniform vec4 shapeColor;
void main() {
    FragColor = shapeColor;
}
)";

// ========================================================
// 5. INPUT CALLBACKS
// ========================================================
void mouse_button_callback(GLFWwindow *window, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS)
    {
        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        int px = static_cast<int>(mx);
        int py = static_cast<int>(SCR_HEIGHT - my); // Balik sumbu Y ke sistem OpenGL

        if (currentTool == MODE_PAINT_BUCKET)
        {
            Color targetCol = getPixel(px, py);
            floodFillCanvas(px, py, COLOR_FLOOD_1, targetCol);

            // Perbarui data tekstur OpenGL dari pixelBuff
            glBindTexture(GL_TEXTURE_2D, canvasTexture);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, SCR_WIDTH, SCR_HEIGHT, GL_RGB, GL_UNSIGNED_BYTE, pixelBuff.data());
            std::cout << "[Paint Bucket] Flood Fill berhasil pada (" << px << ", " << py << ")\n";
        }
    }
}

void processInput(GLFWwindow *window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    // Pemilihan Tool Mode
    if (glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS)
    {
        currentTool = MODE_SELECT_TRANSFORM;
        std::cout << "[Mode] Mode Select & Transform Aktif\n";
    }
    if (glfwGetKey(window, GLFW_KEY_F2) == GLFW_PRESS)
    {
        currentTool = MODE_PAINT_BUCKET;
        std::cout << "[Mode] Mode Paint Bucket Aktif (Klik kanvas untuk mewarnai)\n";
    }

    // Pemilihan Objek Vektor Aktif
    if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS && shapes.size() > 0)
        selectedShapeIndex = 0;
    if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS && shapes.size() > 1)
        selectedShapeIndex = 1;

    if (shapes.empty() || selectedShapeIndex >= static_cast<int>(shapes.size()))
        return;

    CanvasShape &cur = shapes[selectedShapeIndex];

    // Pilar 2: Translasi (W/A/S/D)
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        cur.posX += 0.003f;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        cur.posX -= 0.003f;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        cur.posY += 0.003f;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        cur.posY -= 0.003f;

    // Pilar 2: Rotasi (Q/E)
    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
        cur.rotation += 0.4f;
    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
        cur.rotation -= 0.4f;

    // Pilar 2: Skala (Z/X)
    if (glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS)
    {
        cur.scaleX += 0.003f;
        cur.scaleY += 0.003f;
    }
    if (glfwGetKey(window, GLFW_KEY_X) == GLFW_PRESS)
    {
        cur.scaleX = std::max(0.1f, cur.scaleX - 0.003f);
        cur.scaleY = std::max(0.1f, cur.scaleY - 0.003f);
    }
}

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

    // --- Compile Shader Kanvas Tekstur ---
    unsigned int vsT = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vsT, 1, &texVS, NULL);
    glCompileShader(vsT);
    unsigned int fsT = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fsT, 1, &texFS, NULL);
    glCompileShader(fsT);
    unsigned int texShader = glCreateProgram();
    glAttachShader(texShader, vsT);
    glAttachShader(texShader, fsT);
    glLinkProgram(texShader);
    glDeleteShader(vsT);
    glDeleteShader(fsT);

    // --- Compile Shader Objek Vektor ---
    unsigned int vsV = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vsV, 1, &vectorVS, NULL);
    glCompileShader(vsV);
    unsigned int fsV = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fsV, 1, &vectorFS, NULL);
    glCompileShader(fsV);
    unsigned int vectorShader = glCreateProgram();
    glAttachShader(vectorShader, vsV);
    glAttachShader(vectorShader, fsV);
    glLinkProgram(vectorShader);
    glDeleteShader(vsV);
    glDeleteShader(fsV);

    int transformLoc = glGetUniformLocation(vectorShader, "transform");
    int colorLoc = glGetUniformLocation(vectorShader, "shapeColor");

    // --- Inisialisasi Tekstur Quad Layar Penuh ---
    float quadVertices[] = {
        // positions   // texCoords
        -1.0f, 1.0f, 0.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f,
        1.0f, -1.0f, 1.0f, 0.0f,

        -1.0f, 1.0f, 0.0f, 1.0f,
        1.0f, -1.0f, 1.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f};
    unsigned int quadVAO, quadVBO;
    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // Siapkan Tekstur OpenGL untuk Framebuffer Kanvas
    glGenTextures(1, &canvasTexture);
    glBindTexture(GL_TEXTURE_2D, canvasTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    // ========================================================
    // MEMBUAT OBJEK KANVAS STATIS & OBJEK KOMPLEKS WAJIB
    // ========================================================
    // 1. Gambar beberapa bidang tertutup statis di kanvas (untuk demonstrasi Paint Bucket)
    rasterBresenhamLine(80, 80, 220, 80, COLOR_BORDER);
    rasterBresenhamLine(220, 80, 220, 220, COLOR_BORDER);
    rasterBresenhamLine(220, 220, 80, 220, COLOR_BORDER);
    rasterBresenhamLine(80, 220, 80, 80, COLOR_BORDER);

    rasterMidpointCircle(150, 420, 60, COLOR_BORDER);
    rasterMidpointEllipse(600, 160, 90, 45, COLOR_BORDER);

    // Kirim data buffer kanvas awal ke tekstur GPU
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGB, GL_UNSIGNED_BYTE, pixelBuff.data());

    // 2. Objek Kompleks Vektor 1: Poligon Rumah/Struktur Bangunan
    CanvasShape house;
    house.name = "House_Polygon";
    house.posX = -0.1f;
    house.posY = -0.1f;
    house.color = glm::vec4(0.2f, 0.9f, 1.0f, 1.0f);
    rasterBresenhamLine(-100, -80, 100, -80, COLOR_BORDER, &house.rawPoints);
    rasterBresenhamLine(100, -80, 100, 40, COLOR_BORDER, &house.rawPoints);
    rasterBresenhamLine(100, 40, 0, 120, COLOR_BORDER, &house.rawPoints);
    rasterBresenhamLine(0, 120, -100, 40, COLOR_BORDER, &house.rawPoints);
    rasterBresenhamLine(-100, 40, -100, -80, COLOR_BORDER, &house.rawPoints);
    setupShapeBuffers(house);
    shapes.push_back(house);

    // 3. Objek Kompleks Vektor 2: Sistem Planet Ber-cincin (Saturnus)
    CanvasShape saturn;
    saturn.name = "Saturn_System";
    saturn.posX = 0.5f;
    saturn.posY = 0.4f;
    saturn.color = glm::vec4(1.0f, 0.8f, 0.2f, 1.0f);
    rasterMidpointCircle(0, 0, 55, COLOR_BORDER, &saturn.rawPoints);
    rasterMidpointEllipse(0, 0, 110, 30, COLOR_BORDER, &saturn.rawPoints);
    setupShapeBuffers(saturn);
    shapes.push_back(saturn);

    std::cout << "========================================================\n";
    std::cout << "         MINI 2D CAD & VECTOR PAINT EDITOR              \n";
    std::cout << "========================================================\n";
    std::cout << " Tool Mode:\n";
    std::cout << "  [F1] Mode Select & Transform\n";
    std::cout << "  [F2] Mode Paint Bucket (Flood Fill via Klik Mouse)\n";
    std::cout << " -------------------------------------------------------\n";
    std::cout << " Kontrol Transformasi Komposit:\n";
    std::cout << "  [1] / [2]     : Ganti Objek Aktif\n";
    std::cout << "  W / A / S / D : Translasi\n";
    std::cout << "  Q / E         : Rotasi\n";
    std::cout << "  Z / X         : Skala\n";
    std::cout << "========================================================\n\n";

    glPointSize(3.0f);

    while (!glfwWindowShouldClose(window))
    {
        processInput(window);

        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // --- Langkah 1: Render Kanvas Tekstur (Area Filling / Latar Belakang) ---
        glUseProgram(texShader);
        glBindVertexArray(quadVAO);
        glBindTexture(GL_TEXTURE_2D, canvasTexture);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // --- Langkah 2: Render Objek Vektor dengan Transformasi Komposit ---
        glUseProgram(vectorShader);
        for (int i = 0; i < static_cast<int>(shapes.size()); i++)
        {
            // Transformasi Komposit Wajib: T * R * S
            glm::mat4 model = glm::mat4(1.0f);
            model = glm::translate(model, glm::vec3(shapes[i].posX, shapes[i].posY, 0.0f));
            model = glm::rotate(model, glm::radians(shapes[i].rotation), glm::vec3(0.0f, 0.0f, 1.0f));
            model = glm::scale(model, glm::vec3(shapes[i].scaleX, shapes[i].scaleY, 1.0f));

            glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(model));

            // Highlight objek yang sedang dipilih
            if (i == selectedShapeIndex)
            {
                glUniform4f(colorLoc, 1.0f, 1.0f, 1.0f, 1.0f); // Putih terang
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

    // Bersihkan Resource
    for (auto &s : shapes)
    {
        glDeleteVertexArrays(1, &s.vao);
        glDeleteBuffers(1, &s.vbo);
    }
    glDeleteVertexArrays(1, &quadVAO);
    glDeleteBuffers(1, &quadVBO);
    glDeleteTextures(1, &canvasTexture);
    glDeleteProgram(texShader);
    glDeleteProgram(vectorShader);

    glfwTerminate();
    return 0;
}