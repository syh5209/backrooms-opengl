#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stdio.h>

int main(void) {
    if (!glfwInit()) { printf("glfwInit failed\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow* w = glfwCreateWindow(640, 480, "gltest", NULL, NULL);
    if (!w) { printf("createWindow failed\n"); glfwTerminate(); return 2; }
    glfwMakeContextCurrent(w);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { printf("glad failed\n"); return 3; }
    printf("GL_VERSION=%s\nGL_RENDERER=%s\nGL_VENDOR=%s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER), glGetString(GL_VENDOR));
    glfwDestroyWindow(w);
    glfwTerminate();
    return 0;
}