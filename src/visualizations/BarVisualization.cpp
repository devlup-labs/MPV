#define _USE_MATH_DEFINES  //  Ensures M_PI is defined
#include "BarVisualization.h"
#include "ColorUtils.h"
#include <cmath>
#include <iostream>
#include <vector>

namespace {

void multiplyMatrix(const float* A, const float* B, float* C) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            C[i * 4 + j] = 0;
            for (int k = 0; k < 4; k++) {
                C[i * 4 + j] += A[i * 4 + k] * B[k * 4 + j];
            }
        }
    }
}

void getPerspectiveMatrix(float fov, float aspect, float nearZ, float farZ, float* result) {
    float f = 1.0f / tan(fov / 2.0f);
    for(int i = 0; i < 16; i++) result[i] = 0.0f;
    result[0 * 4 + 0] = f / aspect;
    result[1 * 4 + 1] = f;
    result[2 * 4 + 2] = (farZ + nearZ) / (nearZ - farZ);
    result[2 * 4 + 3] = (2.0f * farZ * nearZ) / (nearZ - farZ);
    result[3 * 4 + 2] = -1.0f;
}

void getRotationMatrixX(float angle, float* result) {
    for(int i = 0; i < 16; i++) result[i] = 0.0f;
    float c = cos(angle);
    float s = sin(angle);
    result[0 * 4 + 0] = 1.0f;
    result[1 * 4 + 1] = c;
    result[1 * 4 + 2] = -s;
    result[2 * 4 + 1] = s;
    result[2 * 4 + 2] = c;
    result[3 * 4 + 3] = 1.0f;
}

void getRotationMatrixY(float angle, float* result) {
    for(int i = 0; i < 16; i++) result[i] = 0.0f;
    float c = cos(angle);
    float s = sin(angle);
    result[0 * 4 + 0] = c;
    result[0 * 4 + 2] = s;
    result[1 * 4 + 1] = 1.0f;
    result[2 * 4 + 0] = -s;
    result[2 * 4 + 2] = c;
    result[3 * 4 + 3] = 1.0f;
}

void getTranslationMatrix(float tx, float ty, float tz, float* result) {
    for(int i = 0; i < 16; i++) result[i] = 0.0f;
    result[0 * 4 + 0] = 1.0f;
    result[1 * 4 + 1] = 1.0f;
    result[2 * 4 + 2] = 1.0f;
    result[3 * 4 + 3] = 1.0f;
    result[0 * 4 + 3] = tx;
    result[1 * 4 + 3] = ty;
    result[2 * 4 + 3] = tz;
}

void addCube(std::vector<float>& vertices, float x, float y, float z, float w, float h, float d, Color c) {
    float v[8][3] = {
        {x, y, z}, {x+w, y, z}, {x+w, y+h, z}, {x, y+h, z}, 
        {x, y, z-d}, {x+w, y, z-d}, {x+w, y+h, z-d}, {x, y+h, z-d} 
    };
    int indices[36] = {
        0, 1, 2, 2, 3, 0, // front
        1, 5, 6, 6, 2, 1, // right
        5, 4, 7, 7, 6, 5, // back
        4, 0, 3, 3, 7, 4, // left
        3, 2, 6, 6, 7, 3, // top
        4, 5, 1, 1, 0, 4  // bottom
    };
    for (int i = 0; i < 6; i++) {
        float faceShade = 1.0f;
        if (i == 1 || i == 3) faceShade = 0.7f; 
        else if (i == 4 || i == 5) faceShade = 0.5f; 
        else if (i == 2) faceShade = 0.8f; 
        
        for (int j = 0; j < 6; j++) {
            int idx = indices[i * 6 + j];
            vertices.push_back(v[idx][0]);
            vertices.push_back(v[idx][1]);
            vertices.push_back(v[idx][2]);
            vertices.push_back(c.r * faceShade);
            vertices.push_back(c.g * faceShade);
            vertices.push_back(c.b * faceShade);
        }
    }
}

}
BarVisualization::BarVisualization() : window(nullptr), vbo(0), vao(0), smoothedFFT(128, 0.0f) {}

BarVisualization::~BarVisualization() {
    cleanup();
}

static void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);  // ✅ Update OpenGL viewport when the window resizes
}

bool BarVisualization::initialize(int windowWidth, int windowHeight) {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW." << std::endl;
        return false;
    }

    window = glfwCreateWindow(windowWidth, windowHeight, "Bar Visualization", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window." << std::endl;
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(window);
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW." << std::endl;
        return false;
    }

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // ✅ Define vertex attribute layout (Position: location 0)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // ✅ Define vertex attribute layout (Color: location 1)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glEnable(GL_DEPTH_TEST);

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    shaderProgram = createShaderProgram("visualizations/vertexShader3D.glsl", "visualizations/fragmentShader.glsl");
    if (shaderProgram == 0) {
        std::cerr << "ERROR: Failed to create shader program!" << std::endl;
        exit(1);
    }

    glUseProgram(shaderProgram);  // ✅ Ensure OpenGL uses the shaders

    return true;
}

void BarVisualization::render(const std::vector<float>& fftMagnitudes) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(shaderProgram);  // ✅ Ensure shaders are active before drawing

    int width, height;
    glfwGetWindowSize(window, &width, &height);
    float aspect = (float)width / (height == 0 ? 1 : height);

    float proj[16], view[16], rotX[16], rotY[16], modelMatrix[16], viewProj[16], mvp[16];
    getPerspectiveMatrix(45.0f * (M_PI / 180.0f), aspect, 0.1f, 100.0f, proj);
    getTranslationMatrix(0.0f, -0.5f, -3.0f, view);
    
    // Rotate to look down slightly and from an angle
    getRotationMatrixX(20.0f * (M_PI / 180.0f), rotX);
    getRotationMatrixY(30.0f * (M_PI / 180.0f), rotY);
    multiplyMatrix(rotX, rotY, modelMatrix);
    
    multiplyMatrix(proj, view, viewProj);
    multiplyMatrix(viewProj, modelMatrix, mvp);
    
    GLint mvpLoc = glGetUniformLocation(shaderProgram, "MVP");
    glUniformMatrix4fv(mvpLoc, 1, GL_TRUE, mvp);

    if (fftMagnitudes.empty()) {
        std::cerr << "ERROR: No FFT data received!\n";
        return;
    }

    size_t numBars = fftMagnitudes.size() / 8; // Reduce number of bars for clarity
    std::vector<float> vertices;

    float barWidth = 4.0f / numBars; // Wider range for 3D
    float maxHeight = 3.0f; // Taller bars in 3D space
    float minHeight = 0.05f; // Minimum bar height to keep them visible

    // Ensure smoothedFFT is the correct size
    if (smoothedFFT.size() != numBars) {
        smoothedFFT.resize(numBars, 0.0f);
    }

    // Find max magnitude for scaling
    float maxMagnitude = 0.0f;
    for (size_t i = 0; i < numBars; ++i) {
        if (fftMagnitudes[i] > maxMagnitude) {
            maxMagnitude = fftMagnitudes[i];
        }
    }
    if (maxMagnitude < 1e-6) {  // Prevent division by zero
        maxMagnitude = 1.0f;
    }

    float decayFactor = 0.9f;

    for (size_t i = 0; i < numBars; ++i) {
        float rawMag = fftMagnitudes[i];

        // Normalize magnitude relative to the maxMagnitude
        float normalizedMag = rawMag / maxMagnitude;

        // Apply log scaling (adding 1 to avoid log(0))
        float logMag = log10(1 + normalizedMag * 10) / log10(2); // Scales between 0 and 1

        // Apply exponential smoothing to stabilize fluctuations
        smoothedFFT[i] = (smoothedFFT[i] * decayFactor) + ((1.0f - decayFactor) * logMag);

        // Compute final height
        float height = smoothedFFT[i] * maxHeight;
        if (height < minHeight) height = minHeight;  // Prevents bars from disappearing

        float x = -2.0f + i * barWidth;
        Color color = getColorFromMagnitude(smoothedFFT[i], 0.0f, 1.0f); // ✅ Dynamic color

        addCube(vertices, x, 0.0f, 0.0f, barWidth * 0.8f, height, 0.4f, color);
    }


    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_DYNAMIC_DRAW);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, vertices.size() / 2);

    glfwSwapBuffers(window);
    glfwPollEvents();
}

bool BarVisualization::shouldClose() {
    return glfwWindowShouldClose(window);
}

void BarVisualization::cleanup() {
    if (vbo != 0) glDeleteBuffers(1, &vbo);
    if (vao != 0) glDeleteVertexArrays(1, &vao);
    if (window) glfwDestroyWindow(window);
    glfwTerminate();
}
