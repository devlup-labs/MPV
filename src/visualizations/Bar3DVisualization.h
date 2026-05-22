#ifndef BAR3D_VISUALIZATION_H
#define BAR3D_VISUALIZATION_H

#include "..\ShaderUtils.h"
#include "BaseVisualization.h"
#include "ColorUtils.h"
#include <vector>
#include <deque>
#include <GL/glew.h>
#include <GLFW/glfw3.h>

class Bar3DVisualization : public BaseVisualization {
public:
    Bar3DVisualization();
    ~Bar3DVisualization();

    bool initialize(int windowWidth, int windowHeight) override;
    void render(const std::vector<float>& fftMagnitudes) override;
    bool shouldClose() override;
    void cleanup() override;

private:
    GLFWwindow* window;
    GLuint vbo, vao;
    GLuint shaderProgram;

    // History buffer for z-axis (time) dimension
    static const size_t HISTORY_LENGTH = 16;
    std::deque<std::vector<float>> fftHistory;

    // Smoothed FFT for current frame
    std::vector<float> smoothedFFT;

    // Camera / projection parameters
    float cameraAngleX;
    float cameraAngleY;
    float cameraDistance;
    float autoRotation;

    // Mouse state for interactive rotation
    bool mouseDragging;
    double lastMouseX, lastMouseY;

    // Perspective projection matrix helper
    std::vector<float> perspectiveMatrix(float fov, float aspect, float near, float far);
    std::vector<float> lookAtMatrix(float eyeX, float eyeY, float eyeZ,
                                     float centerX, float centerY, float centerZ,
                                     float upX, float upY, float upZ);
    std::vector<float> multiplyMat4(const std::vector<float>& a, const std::vector<float>& b);

    // Callbacks
    static void framebufferSizeCallback(GLFWwindow* window, int width, int height);
    static void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    static void cursorPosCallback(GLFWwindow* window, double xpos, double ypos);
    static void scrollCallback(GLFWwindow* window, double xoffset, double yoffset);
};

#endif
