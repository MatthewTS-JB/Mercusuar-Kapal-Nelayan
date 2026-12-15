// LIBRARY
#include <glad/glad.h>  //loader fungsi OpenGL (inisiasi ini dulu)
#include <GLFW/glfw3.h> //Membuat window dan menerima input

// LIBRARY MATEMATIKA OPENGL (KHUSUS GRAFIK : rotasi, translasi, proyeksi)
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <vector>    //struktur data array dinamis
#include <cmath>     //library matematika standar C++ (menghitung rotasi, jarak, dan orbit)
#include <algorithm> //Standar Template Library untuk algoritma umum (sort, find, max)
#include <iostream>  //library input/output (std::cout, std::cin)

// KONSTANTA & SETUP
// mendefinisikan nilai pi, dipakai untuk hitung sudut rotasi orbit (misalnya 360° = 2π radian)
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// RESOLUSI LAYAR
// titik tengah berada di koordinat (0,0)
const unsigned int SCR_WIDTH = 800;  // lebar
const unsigned int SCR_HEIGHT = 600; // tinggi

// REPRESENTASI KOORDINAT 3D SEDERHANA
struct Point
{
    float x, y, z;
};

// Variabel kontrol kamera / view
float scaleView = 1.0f;
float panX = 0.0f;
float panY = 0.0f;

// Jari-jari lintasan orbit lingkaran
const int radiusOrbitBumi = 130;
const int radiusOrbitMars = 220;

// Variabel sudut animasi (kecepatan awal)
float sudutOrbitBumi = 0.0f;
float sudutRotasiBumi = 0.0f;
float sudutOrbitMars = 0.0f;
float sudutRotasiMars = 0.0f;
float sudutRadar = 0.0f;

// SHADER
// VERTEX SHADER == menentukan posisi titik
// RASTERIZER == mengubah titik jadi fragmen
// FRAGMENT SHADER == warna pixel

const char *vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 transform;
void main()
{
    gl_Position = transform * vec4(aPos, 1.0);
}
)";

// Menentukan WARNA
const char *fragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;
uniform vec4 shapeColor;    
void main()
{
    FragColor = shapeColor;
}
)";

// CALLBACK
// otomatis merubah viewport menyesuaikan jendela yang baru secara proporsional
void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
    glViewport(0, 0, width, height);
}

void processInput(GLFWwindow *window)
{
    // glfwGetKey == cek tombol ditekan?

    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    // GLFW_KEY_W == kode tombol W di keyboard
    //  INPUT ZOOM IN/OUT (SCALING)
    if (glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS)
        scaleView += 0.003f;
    if (glfwGetKey(window, GLFW_KEY_X) == GLFW_PRESS)
        scaleView = std::max(0.2f, scaleView - 0.003f);

    // NAVIGASI KAMERA
    // W = NAIK
    // S = TURUN
    // A = KIRI
    // D = KANAN
    // panY = vertikal
    // panX = horizontal
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        panY += 0.003f; // W = KEATAS
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        panY -= 0.003f; // S = KEBAWAH
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        panX -= 0.003f; // A = KE-KIRI
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        panX += 0.003f; // A = KE-KANAN

    // Reset posisi dan zoom
    if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS)
    {
        scaleView = 1.0f;
        panX = 0.0f;
        panY = 0.0f;
    }
}

// -1.0 , 0.0, 1.0
// ALGORITMA BRESENHAM LINE

void generateBresenhamLine(int x0, int y0, int x1, int y1, std::vector<Point> &pixels)
{
    // dx,dy = jarak horizontal & vertikal
    // sx, sy= arah langkah (positif/negatif)
    // err   = error term, dipakai untuk menentukan kapan harus naik/turun pixel
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    while (true)
    {
        // NDC   = Normalized Device Coordinates (Range -1.0 sampai +1.0)
        // 1.0f kanan layar, 0.0f tengah layar, -1.0f kiri layar
        float ndcX = static_cast<float>(x0) / 400.0f; // dikonversi
        float ndcY = static_cast<float>(y0) / 300.0f; // dikonversi
        pixels.push_back({ndcX, ndcY, 0.0f});         // simpan titik ke vector untuk digambar

        // koordinat pixel layar, ubah ke koordinat openGL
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

// MIDPOINT CIRCLE (ALGORITMA MENGGAMBAR LINGKARAN)
// Digunakan untuk lintasan orbit bulat putus-putus
std::vector<Point> generateDashedCircle(int xc, int yc, int r)
{
    std::vector<Point> pixels;
    int x = 0, y = r;  // x,y titik awal di atas lingkaran
    int p = 3 - 2 * r; // p parameter keputusan
    int counter = 0;   // efek garis putus-putus

    auto plot8Way = [&](int cX, int cY, int px, int py)
    {
        // 8 titik simetri lingkaran
        int points[8][2] = {
            {cX + px, cY + py},
            {cX - px, cY + py},
            {cX + px, cY - py},
            {cX - px, cY - py},
            {cX + py, cY + px},
            {cX - py, cY + px},
            {cX + py, cY - px},
            {cX - py, cY - px}};
        for (int i = 0; i < 8; i++)
        {
            if (counter % 8 < 3)
            {
                // Efek garis putus-putus
                // 8 titik, hanya 2 yang digambar
                // efek putus‑putus muncul karena sebagian titik dilewati.
                float ndcX = static_cast<float>(points[i][0]) / 400.0f;
                float ndcY = static_cast<float>(points[i][1]) / 300.0f;
                pixels.push_back({ndcX, ndcY, 0.0f});
            }
        }
        counter++;
    };

    plot8Way(xc, yc, x, y);
    while (x <= y)
    {
        if (p < 0) // titik berikutnya tetap di atas
        {
            p += 4 * x + 6;
        }
        else // titik berikutnya turun (y berkurang)
        {
            p += 4 * (x - y) + 10;
            y--;
        }
        x++; // geser ke kanan
        plot8Way(xc, yc, x, y);
    }
    return pixels;
}

// SCAN-LNE CIRCLE FILL
// Menghasilkan lingkaran padat (filled circle)
// Digunakan untuk mewarnai interior planet dan matahari secara solid
std::vector<Point> scanlineCircle(int r)
{
    std::vector<Point> pixels;
    for (int dy = -r; dy <= r; dy++)
    {
        int dx = static_cast<int>(std::round(std::sqrt(r * r - dy * dy)));
        for (int x = -dx; x <= dx; x++)
        {
            float ndcX = static_cast<float>(x) / 400.0f;
            float ndcY = static_cast<float>(dy) / 300.0f;
            pixels.push_back({ndcX, ndcY, 0.0f});
        }
    }
    return pixels;
} // setiap iterasi dy menggambar satu “garis horizontal” di dalam lingkaran.

// SETUPVAO
// vao = vertex array object
// vbo = vertex buffer object
// points = kumpulan titik
void setupVAO(unsigned int &vao, unsigned int &vbo, const std::vector<Point> &points)
{
    // anggap seperti membuat folder kosong di GPU
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    // aktifkan (seperti membuka folder)
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // kirim data titik (points) ke GPU
    glBufferData(GL_ARRAY_BUFFER, points.size() * sizeof(Point), points.data(), GL_STATIC_DRAW);

    // menjelaskan ke GPU bahwa tiap vertex memiliki 3komponen float (x,y,z)

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Point), (void *)0);
    glEnableVertexAttribArray(0); // aktifkat atribut supaay shader bisa baca
}

int main()
{
    std::cout << "=======================================================\n";
    std::cout << "              TATA SURYA 2D & RADAR                    \n";
    std::cout << "=======================================================\n";
    std::cout << " Navigasi Keyboard:\n";
    std::cout << "  [W] Geser Ke Atas        [S] Geser Ke Bawah\n";
    std::cout << "  [A] Geser Ke Kiri        [D] Geser Ke Kanan\n";
    std::cout << "  [Z] Zoom In              [X] Zoom Out\n";
    std::cout << "  [R] Reset Kamera         [ESC] Keluar\n";
    std::cout << "=======================================================\n\n";

    // INSIALISASI GLFW
    if (!glfwInit())
        return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // BUAT WINDOW
    GLFWwindow *window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Tata Surya 2D", NULL, NULL);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);                                    // menghubungkan openGL dengan window
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback); // menyesuaikan viewport

    // LOAD GLAD
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
        return -1;

    // Compile Shader Program
    // GLSL (Graphics Library Shading Language)
    unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
    glCompileShader(vertexShader);

    unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
    glCompileShader(fragmentShader);

    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    int transformLoc = glGetUniformLocation(shaderProgram, "transform");
    int colorLoc = glGetUniformLocation(shaderProgram, "shapeColor");

    // =========================================================================
    //                          PEMBUATAN OBJEK
    // =========================================================================

    // 1. MATAHARI
    // memanggil function scanlineCircle
    std::vector<Point> matahari = scanlineCircle(42);

    // 2. PLANET BUMI: BIRU
    // memanggil function scanlineCircle
    std::vector<Point> bumi = scanlineCircle(16);

    // 3. PLANET MARS: ORANGE
    // memanggil function scanlineCircle
    std::vector<Point> mars = scanlineCircle(22);

    // 4. ORBIT LINGKARAN (PUTUS-PUTUS)
    // memanggil function generateDashedCircle
    std::vector<Point> orbitBumi = generateDashedCircle(0, 0, radiusOrbitBumi);
    std::vector<Point> orbitMars = generateDashedCircle(0, 0, radiusOrbitMars);

    // 5. JARUM RADAR: HIJAU
    std::vector<Point> garisRadar;
    generateBresenhamLine(0, 0, 0, 230, garisRadar);

    // Alokasi Buffer GPU
    unsigned int vaoSun, vboSun;
    setupVAO(vaoSun, vboSun, matahari);

    unsigned int vaoEarth, vboEarth;
    setupVAO(vaoEarth, vboEarth, bumi);

    unsigned int vaoMars, vboMars;
    setupVAO(vaoMars, vboMars, mars);

    unsigned int vaoOrbit1, vboOrbit1, vaoOrbit2, vboOrbit2;
    setupVAO(vaoOrbit1, vboOrbit1, orbitBumi);
    setupVAO(vaoOrbit2, vboOrbit2, orbitMars);

    unsigned int vaoRadar, vboRadar;
    setupVAO(vaoRadar, vboRadar, garisRadar);

    glPointSize(2.5f);

    while (!glfwWindowShouldClose(window))
    {
        processInput(window);

        sudutOrbitBumi += 0.05f; // Orbit Bumi
        sudutRotasiBumi += 0.1f; // Rotasi Bumi

        sudutOrbitMars += 0.02f;  // Orbit Mars
        sudutRotasiMars += 0.08f; // Rotasi Mars

        sudutRadar += 0.1f; // Kecepatan jarum radar berputar

        glClearColor(0.04f, 0.04f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(shaderProgram);

        // BAGIAN RENDER LOOP
        //  1. PANNING & ZOOMING
        glm::mat4 view = glm::mat4(1.0f);
        view = glm::translate(view, glm::vec3(panX, panY, 0.0f));
        view = glm::scale(view, glm::vec3(scaleView, scaleView, 1.0f));

        // 2. GAMBAR LINTASAN ORBIT
        glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniform4f(colorLoc, 0.35f, 0.4f, 0.5f, 1.0f);
        glBindVertexArray(vaoOrbit1);
        glDrawArrays(GL_POINTS, 0, orbitBumi.size());

        glBindVertexArray(vaoOrbit2);
        glDrawArrays(GL_POINTS, 0, orbitMars.size());

        // FORMAT COLOR LOC
        // RGBA (RED, GREEN, BLUE, ALPHA (transparansi  ))
        //  3. GAMBAR JARUM RADAR
        glm::mat4 matRadar = view;
        matRadar = glm::rotate(matRadar, glm::radians(sudutRadar), glm::vec3(0.0f, 0.0f, 1.0f));
        glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(matRadar));
        glUniform4f(colorLoc, 0.0f, 0.85f, 0.35f, 1.0f); // WARNA: HIJAU
        glBindVertexArray(vaoRadar);
        glDrawArrays(GL_POINTS, 0, garisRadar.size());

        // 4. GAMBAR MATAHARI
        glm::mat4 matMatahari = view;
        glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(matMatahari));
        glUniform4f(colorLoc, 1.0f, 0.85f, 0.1f, 1.0f); // WARNA: KUNING TERANG
        glBindVertexArray(vaoSun);
        glDrawArrays(GL_POINTS, 0, matahari.size());

        // 5. GAMBAR BUMI (Transformasi Total = T * R * S)
        float radBumi = glm::radians(sudutOrbitBumi);
        float posisiX_Bumi = (static_cast<float>(radiusOrbitBumi) / 400.0f) * cos(radBumi);
        float posisiY_Bumi = (static_cast<float>(radiusOrbitBumi) / 300.0f) * sin(radBumi);

        glm::mat4 matBumi = view;
        matBumi = glm::translate(matBumi, glm::vec3(posisiX_Bumi, posisiY_Bumi, 0.0f));
        matBumi = glm::rotate(matBumi, glm::radians(sudutRotasiBumi), glm::vec3(0.0f, 0.0f, 1.0f));
        glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(matBumi));
        glUniform4f(colorLoc, 0.2f, 0.6f, 1.0f, 1.0f); // WARNA: BIRU SOLID
        glBindVertexArray(vaoEarth);
        glDrawArrays(GL_POINTS, 0, bumi.size());

        // 6. GAMBAR MARS (Transformasi Total = T * R * S)
        float radMars = glm::radians(sudutOrbitMars);
        float posisiX_Mars = (static_cast<float>(radiusOrbitMars) / 400.0f) * cos(radMars);
        float posisiY_Mars = (static_cast<float>(radiusOrbitMars) / 300.0f) * sin(radMars);

        glm::mat4 matMars = view;
        matMars = glm::translate(matMars, glm::vec3(posisiX_Mars, posisiY_Mars, 0.0f));
        matMars = glm::rotate(matMars, glm::radians(sudutRotasiMars), glm::vec3(0.0f, 0.0f, 1.0f));
        glUniformMatrix4fv(transformLoc, 1, GL_FALSE, glm::value_ptr(matMars));
        glUniform4f(colorLoc, 0.95f, 0.45f, 0.2f, 1.0f); // WARNA: ORANGE
        glBindVertexArray(vaoMars);
        glDrawArrays(GL_POINTS, 0, mars.size());

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // MEMBERSIHKAN BUFFER GPU
    glDeleteVertexArrays(1, &vaoSun);
    glDeleteBuffers(1, &vboSun);
    glDeleteVertexArrays(1, &vaoEarth);
    glDeleteBuffers(1, &vboEarth);
    glDeleteVertexArrays(1, &vaoMars);
    glDeleteBuffers(1, &vboMars);
    glDeleteVertexArrays(1, &vaoOrbit1);
    glDeleteBuffers(1, &vboOrbit1);
    glDeleteVertexArrays(1, &vaoOrbit2);
    glDeleteBuffers(1, &vboOrbit2);
    glDeleteVertexArrays(1, &vaoRadar);
    glDeleteBuffers(1, &vboRadar);
    glDeleteProgram(shaderProgram);

    glfwTerminate();
    return 0;
}