#define _USE_MATH_DEFINES
#include "Bar3DVisualization.h"
#include <cmath>
#include <iostream>
#include <algorithm>

// ─── Constructor / Destructor ───────────────────────────────────────────────

Bar3DVisualization::Bar3DVisualization()
    : window(nullptr), vbo(0), vao(0), shaderProgram(0),
      cameraAngleX(25.0f), cameraAngleY(-35.0f), cameraDistance(8.0f), autoRotation(0.0f),
      mouseDragging(false), lastMouseX(0), lastMouseY(0),
      smoothedFFT(128, 0.0f) {}

Bar3DVisualization::~Bar3DVisualization() { cleanup(); }

// ─── Callbacks ──────────────────────────────────────────────────────────────

void Bar3DVisualization::framebufferSizeCallback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void Bar3DVisualization::mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    auto* self = static_cast<Bar3DVisualization*>(glfwGetWindowUserPointer(window));
    if (!self) return;
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        self->mouseDragging = (action == GLFW_PRESS);
        glfwGetCursorPos(window, &self->lastMouseX, &self->lastMouseY);
    }
}

void Bar3DVisualization::cursorPosCallback(GLFWwindow* window, double xpos, double ypos) {
    auto* self = static_cast<Bar3DVisualization*>(glfwGetWindowUserPointer(window));
    if (!self || !self->mouseDragging) return;
    double dx = xpos - self->lastMouseX;
    double dy = ypos - self->lastMouseY;
    self->cameraAngleY += (float)dx * 0.3f;
    self->cameraAngleX += (float)dy * 0.3f;
    self->cameraAngleX = std::clamp(self->cameraAngleX, -89.0f, 89.0f);
    self->lastMouseX = xpos;
    self->lastMouseY = ypos;
}

void Bar3DVisualization::scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    auto* self = static_cast<Bar3DVisualization*>(glfwGetWindowUserPointer(window));
    if (!self) return;
    self->cameraDistance -= (float)yoffset * 0.5f;
    self->cameraDistance = std::clamp(self->cameraDistance, 3.0f, 20.0f);
}

// ─── Matrix Helpers ─────────────────────────────────────────────────────────

std::vector<float> Bar3DVisualization::perspectiveMatrix(float fov, float aspect, float nearP, float farP) {
    float f = 1.0f / tanf(fov * 0.5f * (float)M_PI / 180.0f);
    float rangeInv = 1.0f / (nearP - farP);
    return {
        f / aspect, 0, 0, 0,
        0, f, 0, 0,
        0, 0, (nearP + farP) * rangeInv, -1,
        0, 0, 2.0f * nearP * farP * rangeInv, 0
    };
}

std::vector<float> Bar3DVisualization::lookAtMatrix(float eyeX, float eyeY, float eyeZ,
                                                      float centerX, float centerY, float centerZ,
                                                      float upX, float upY, float upZ) {
    float fX = centerX - eyeX, fY = centerY - eyeY, fZ = centerZ - eyeZ;
    float fLen = sqrtf(fX * fX + fY * fY + fZ * fZ);
    fX /= fLen; fY /= fLen; fZ /= fLen;

    float sX = fY * upZ - fZ * upY;
    float sY = fZ * upX - fX * upZ;
    float sZ = fX * upY - fY * upX;
    float sLen = sqrtf(sX * sX + sY * sY + sZ * sZ);
    sX /= sLen; sY /= sLen; sZ /= sLen;

    float uX = sY * fZ - sZ * fY;
    float uY = sZ * fX - sX * fZ;
    float uZ = sX * fY - sY * fX;

    return {
        sX, uX, -fX, 0,
        sY, uY, -fY, 0,
        sZ, uZ, -fZ, 0,
        -(sX * eyeX + sY * eyeY + sZ * eyeZ),
        -(uX * eyeX + uY * eyeY + uZ * eyeZ),
        (fX * eyeX + fY * eyeY + fZ * eyeZ),
        1
    };
}

std::vector<float> Bar3DVisualization::multiplyMat4(const std::vector<float>& a, const std::vector<float>& b) {
    std::vector<float> result(16, 0.0f);
    for (int col = 0; col < 4; col++) {
        for (int row = 0; row < 4; row++) {
            for (int k = 0; k < 4; k++) {
                result[col * 4 + row] += a[k * 4 + row] * b[col * 4 + k];
            }
        }
    }
    return result;
}

// ─── Initialize ─────────────────────────────────────────────────────────────

bool Bar3DVisualization::initialize(int windowWidth, int windowHeight) {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW." << std::endl;
        return false;
    }

    window = glfwCreateWindow(windowWidth, windowHeight, "3D Bar Visualization", nullptr, nullptr);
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

    glfwSetWindowUserPointer(window, this);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetCursorPosCallback(window, cursorPosCallback);
    glfwSetScrollCallback(window, scrollCallback);

    // Enable depth testing for 3D
    glEnable(GL_DEPTH_TEST);

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // Position: location 0 (3 components for 3D)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Color: location 1
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glClearColor(0.05f, 0.05f, 0.1f, 1.0f);

    // Use 3D shaders
    shaderProgram = createShaderProgram("visualizations/vertexShader3D.glsl", "visualizations/fragmentShader.glsl");
    if (shaderProgram == 0) {
        std::cerr << "ERROR: Failed to create 3D shader program!" << std::endl;
        return false;
    }

    glUseProgram(shaderProgram);

    // Pre-fill history with empty data
    std::vector<float> empty(64, 0.0f);
    for (size_t i = 0; i < HISTORY_LENGTH; ++i) {
        fftHistory.push_front(empty);
    }

    return true;
}

// ─── Render ─────────────────────────────────────────────────────────────────

void Bar3DVisualization::render(const std::vector<float>& fftMagnitudes) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(shaderProgram);

    if (fftMagnitudes.empty()) return;

    // Number of frequency bars on x-axis
    size_t numBars = fftMagnitudes.size() / 8;
    if (numBars < 1) numBars = 1;

    // Ensure smoothedFFT is the right size
    if (smoothedFFT.size() != numBars) smoothedFFT.resize(numBars, 0.0f);

    // ── Smooth current FFT data ──
    float maxMagnitude = 0.0f;
    for (size_t i = 0; i < numBars; ++i) {
        if (i < fftMagnitudes.size() && fftMagnitudes[i] > maxMagnitude)
            maxMagnitude = fftMagnitudes[i];
    }
    if (maxMagnitude < 1e-6f) maxMagnitude = 1.0f;

    float decayFactor = 0.9f;
    for (size_t i = 0; i < numBars; ++i) {
        float rawMag = (i < fftMagnitudes.size()) ? fftMagnitudes[i] : 0.0f;
        float normalizedMag = rawMag / maxMagnitude;
        float logMag = log10(1.0f + normalizedMag * 10.0f) / log10(2.0f);
        smoothedFFT[i] = smoothedFFT[i] * decayFactor + (1.0f - decayFactor) * logMag;
    }

    // Push to history (newest at front)
    fftHistory.push_front(smoothedFFT);
    if (fftHistory.size() > HISTORY_LENGTH) fftHistory.pop_back();

    // ── Build 3D bar vertices ──
    std::vector<float> vertices;
    float barWidth = 0.7f;
    float barDepth = 0.7f;
    float spacing = 0.3f;
    float zSpacing = 1.2f;

    for (size_t z = 0; z < fftHistory.size(); ++z) {
        const auto& frame = fftHistory[z];
        float zPos = -(float)z * zSpacing;

        for (size_t i = 0; i < numBars && i < frame.size(); ++i) {
            float height = frame[i] * 2.5f;
            if (height < 0.02f) height = 0.02f;

            float xPos = (float)i * (barWidth + spacing) - (numBars * (barWidth + spacing)) * 0.5f;
            float yPos = 0.0f;

            // Color: unique per frequency, fading with z-distance
            Color color = getColorFromMagnitude(frame[i], 0.0f, 1.0f);
            float zFade = 1.0f - ((float)z / (float)HISTORY_LENGTH) * 0.5f;
            float cr = color.r * zFade;
            float cg = color.g * zFade;
            float cb = color.b * zFade;

            // Build 6 faces of a 3D box
            float x0 = xPos, x1 = xPos + barWidth;
            float y0 = yPos, y1 = yPos + height;
            float z0 = zPos, z1 = zPos + barDepth;

            // Front face
            vertices.insert(vertices.end(), { x0,y0,z1, cr,cg,cb, x1,y0,z1, cr,cg,cb, x0,y1,z1, cr,cg,cb,
                                               x1,y0,z1, cr,cg,cb, x1,y1,z1, cr,cg,cb, x0,y1,z1, cr,cg,cb });
            // Back face
            vertices.insert(vertices.end(), { x1,y0,z0, cr,cg,cb, x0,y0,z0, cr,cg,cb, x1,y1,z0, cr,cg,cb,
                                               x0,y0,z0, cr,cg,cb, x0,y1,z0, cr,cg,cb, x1,y1,z0, cr,cg,cb });
            // Left face
            vertices.insert(vertices.end(), { x0,y0,z0, cr,cg,cb, x0,y0,z1, cr,cg,cb, x0,y1,z0, cr,cg,cb,
                                               x0,y0,z1, cr,cg,cb, x0,y1,z1, cr,cg,cb, x0,y1,z0, cr,cg,cb });
            // Right face
            vertices.insert(vertices.end(), { x1,y0,z1, cr,cg,cb, x1,y0,z0, cr,cg,cb, x1,y1,z1, cr,cg,cb,
                                               x1,y0,z0, cr,cg,cb, x1,y1,z0, cr,cg,cb, x1,y1,z1, cr,cg,cb });
            // Top face (brighter)
            float tr = std::min(cr * 1.3f, 1.0f), tg = std::min(cg * 1.3f, 1.0f), tb = std::min(cb * 1.3f, 1.0f);
            vertices.insert(vertices.end(), { x0,y1,z1, tr,tg,tb, x1,y1,z1, tr,tg,tb, x0,y1,z0, tr,tg,tb,
                                               x1,y1,z1, tr,tg,tb, x1,y1,z0, tr,tg,tb, x0,y1,z0, tr,tg,tb });
            // Bottom face
            float br2 = cr * 0.4f, bg2 = cg * 0.4f, bb2 = cb * 0.4f;
            vertices.insert(vertices.end(), { x0,y0,z0, br2,bg2,bb2, x1,y0,z0, br2,bg2,bb2, x0,y0,z1, br2,bg2,bb2,
                                               x1,y0,z0, br2,bg2,bb2, x1,y0,z1, br2,bg2,bb2, x0,y0,z1, br2,bg2,bb2 });
        }
    }

    // ── Camera setup ──
    autoRotation += 0.15f;
    float totalAngleY = cameraAngleY + autoRotation;
    float radX = cameraAngleX * (float)M_PI / 180.0f;
    float radY = totalAngleY * (float)M_PI / 180.0f;

    float eyeX = cameraDistance * cosf(radX) * sinf(radY);
    float eyeY = cameraDistance * sinf(radX) + 2.0f;
    float eyeZ = cameraDistance * cosf(radX) * cosf(radY);

    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    float aspect = (height > 0) ? (float)width / (float)height : 1.0f;

    auto proj = perspectiveMatrix(45.0f, aspect, 0.1f, 100.0f);
    auto view = lookAtMatrix(eyeX, eyeY, eyeZ, 0, 1.0f, -HISTORY_LENGTH * 0.5f, 0, 1, 0);
    auto mvp = multiplyMat4(proj, view);

    // Upload MVP matrix
    GLint mvpLoc = glGetUniformLocation(shaderProgram, "uMVP");
    glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, mvp.data());

    // Draw
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_DYNAMIC_DRAW);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(vertices.size() / 6));

    glfwSwapBuffers(window);
    glfwPollEvents();
}

// ─── Should Close / Cleanup ─────────────────────────────────────────────────

bool Bar3DVisualization::shouldClose() { return glfwWindowShouldClose(window); }

void Bar3DVisualization::cleanup() {
    if (vbo != 0) glDeleteBuffers(1, &vbo);
    if (vao != 0) glDeleteVertexArrays(1, &vao);
    if (window) glfwDestroyWindow(window);
    glfwTerminate();
}
