#define _CRT_SECURE_NO_WARNINGS
#define GLM_ENABLE_EXPERIMENTAL

#include <iostream>
#include <fstream>

// GLEW
#define GLEW_STATIC
#include <GL/glew.h>

// GLFW
#include <GLFW/glfw3.h>

#include <glm/gtc/type_ptr.hpp>

#include "ShaderProgram.h"
#include "Camera.h"
#include "Fractal.h"

using RTPipeline = std::pair<GLuint, GLuint>; // compute_program, display_program

constexpr int WINDOW_WIDTH = 3200;
constexpr int WINDOW_HEIGHT = 1800;
constexpr double WINDOW_ASPECT_RATIO = static_cast<double>(WINDOW_WIDTH) / WINDOW_HEIGHT;

GLFWwindow* initOpenGL();

GLuint initRealTime(GLuint* VAO);
RTPipeline initRT(GLuint* VAO);

void realTimeLoop(GLFWwindow *window, GLuint shader_program, GLuint VAO);
void rtLoop(GLFWwindow* window, GLuint compute_program, GLuint display_program, GLuint VAO, GLuint accumulation_texture, const RenderingInfo &ray_tracing_info);

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mode);
void key_callback_rt(GLFWwindow* window, int key, int scancode, int action, int mode);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void mouse_callback_rt(GLFWwindow* window, double xpos, double ypos);
bool processInput(float deltaTime);
bool processCommand(std::istream &is);
void initRenderingInfo(const char *path);

Camera camera;

// 按键状态
bool keys[1024];
float lastX = 500, lastY = 500; // 初始化为窗口中心
bool firstMouse = true;
bool mouseCaptured = true; // 鼠标是否被捕获

RenderingInfo rendering_info(
    8,  // power
    20, // max iterations
    { glm::vec3(0.4f, 0.6f, 0.9f), 0.0f, 1.0f }, // material
    1.7777777777777778f, // aspect ratio
    1,  // fractal id
    0.001f,  // normal epsilon
    10.0f, // max sight distance
    0.0001f  // hit surface epsilon
);

int main(int argc, char* argv[]) {
	initRenderingInfo(argc == 2 ? argv[1] : "settings.txt");

    GLFWwindow* window = initOpenGL();

    GLuint VAO;
    GLuint shader_program = initRealTime(&VAO);

    glfwSetKeyCallback(window, key_callback);
    glfwSetCursorPosCallback(window, mouse_callback);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT);

    glUseProgram(shader_program);

	rendering_info.getLocations(shader_program);
    rendering_info.sendInfo();

    // 初始化按键状态数组
    for (int i = 0; i < 1024; i++)
        keys[i] = false;
    // 设置初始鼠标位置到中心
    glfwSetCursorPos(window, lastX, lastY);

	realTimeLoop(window, shader_program, VAO);

    // 初始化RT模式
    auto t = initRT(&VAO); // 复用同一个VAO
	auto compute_program = t.first;
	auto display_program = t.second;

    glfwSetKeyCallback(window, key_callback_rt);
    glfwSetCursorPosCallback(window, mouse_callback_rt);

    // 创建累积纹理（RGBA32F）
    GLuint accumulationTexture;
    glGenTextures(1, &accumulationTexture);
    glBindTexture(GL_TEXTURE_2D, accumulationTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT,
        0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    // 设置显示程序的纹理uniform
    glUseProgram(display_program);
    GLint texLoc = glGetUniformLocation(display_program, "accumulationTexture");
    glUniform1i(texLoc, 0);

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);  // 释放老鼠

	rendering_info.getLocations(compute_program);

    // 进入RT渲染循环
    rtLoop(window, compute_program, display_program, VAO, accumulationTexture, rendering_info);

    // 清理资源
    glDeleteTextures(1, &accumulationTexture);
    glDeleteProgram(compute_program);
    glDeleteProgram(display_program);
    glDeleteProgram(shader_program);
    glDeleteVertexArrays(1, &VAO);

    glfwTerminate();

    return 0;
}

bool params_modified = false;

bool processCommand(std::istream& is) {
    std::string oper;
    if (!(is >> oper))
        return false;
#define MODIFY(name, value) \
    else if (oper == #name) { \
        is >> (value); \
        std::cout << "Set " #name " to " << (value) << std::endl; \
        params_modified = true; \
    }

    if (oper == "exit") {
        exit(0);
    }
    MODIFY(power, rendering_info.power)
        MODIFY(maxIter, rendering_info.maxIter)
        MODIFY(albedo.r, rendering_info.material.albedo.r)
        MODIFY(albedo.g, rendering_info.material.albedo.g)
        MODIFY(albedo.b, rendering_info.material.albedo.b)
        MODIFY(metallic, rendering_info.material.metallic)
        MODIFY(roughness, rendering_info.material.roughness)
        MODIFY(aspectRatio, rendering_info.aspectRatio)
        MODIFY(fractalId, rendering_info.fractalId)
        MODIFY(normalEpsilon, rendering_info.normalEpsilon)
        MODIFY(maxSightDistance, rendering_info.maxSightDistance)
        MODIFY(hitSurfaceEpsilon, rendering_info.hitSurfaceEpsilon)
    else {
		std::cout << "Unknown command: " << oper << std::endl;
    }

#undef MODIFY
    return true;
}

void initRenderingInfo(const char *path) {
	std::ifstream fin(path);
    if (!fin.is_open()) {
        std::cout << "settings file " << path << " isn't detected." << std::endl;
        return;
	}
    while (processCommand(fin));
	fin.close();
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mode) {
    // ESC键退出
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(window, GL_TRUE);

    // Alt键切换鼠标捕获状态
    if ((key == GLFW_KEY_LEFT_ALT || key == GLFW_KEY_RIGHT_ALT)) {
        if (action == GLFW_PRESS)
            mouseCaptured = false;
        else if (action == GLFW_RELEASE)
            mouseCaptured = true;
        if (mouseCaptured) {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            // 重置鼠标位置到中心
            glfwSetCursorPos(window, 500, 500);
            lastX = 500;
            lastY = 500;
            firstMouse = true;
        }
        else {
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
    } else if (key == GLFW_KEY_P && action == GLFW_PRESS) {
        processCommand(std::cin);
	}

    // 记录按键状态（按下/释放）
    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS)
            keys[key] = true;
        else if (action == GLFW_RELEASE)
            keys[key] = false;
    }
}

void key_callback_rt(GLFWwindow* window, int key, int scancode, int action, int mode) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(window, GL_TRUE);

    if (key == GLFW_KEY_P && action == GLFW_PRESS) {
        processCommand(std::cin);
    }
}

// 鼠标回调函数
void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    if (!mouseCaptured) return; // 如果鼠标未被捕获，不处理鼠标移动

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
        return;
    }

    float xoffset = lastX - xpos; // 反转X坐标
    float yoffset = lastY - ypos; // 反转Y坐标

    // 重置鼠标位置到中心后，偏移量可能会很大，需要限制
    if (abs(xoffset) > 100 || abs(yoffset) > 100) {
        lastX = xpos;
        lastY = ypos;
        return;
    }

    lastX = xpos;
    lastY = ypos;

    const float sensitivity = 0.1f;
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    camera.rotateYaw(glm::radians(xoffset));
    camera.rotatePitch(glm::radians(yoffset));
}

void mouse_callback_rt(GLFWwindow* window, double xpos, double ypos) {}

// 处理连续按键输入的函数（在渲染循环中调用）
// 返回值：渲染循环是否还要继续运行
bool processInput(float deltaTime) {
    float moveSpeed = 1.0f * deltaTime * sdf(rendering_info.fractalId, camera.getPos(), rendering_info);

    // 地平面移动（WASD）
    if (keys[GLFW_KEY_W])
        camera.moveForward(moveSpeed);
    if (keys[GLFW_KEY_S])
        camera.moveForward(-moveSpeed);
    if (keys[GLFW_KEY_A])
        camera.moveRight(-moveSpeed);
    if (keys[GLFW_KEY_D])
        camera.moveRight(moveSpeed);

    // 垂直移动（SPACE向上，LCTRL向下）
    if (keys[GLFW_KEY_SPACE])
        camera.moveUp(moveSpeed);
    if (keys[GLFW_KEY_LEFT_CONTROL])
        camera.moveUp(-moveSpeed);

    if (keys[GLFW_KEY_ENTER]) // 按下回车键退出
		return false;
    return true;
}

GLFWwindow* initOpenGL() {

    //initialize GLFW
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_RESIZABLE, GL_FALSE);

    // create window
    GLFWwindow* window = glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Fractal Ray Marching & Ray Tracing", nullptr, nullptr);
    if (window == nullptr) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return nullptr;
    }
    glfwMakeContextCurrent(window);

    // initialize GLEW
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cout << "Failed to initialize GLEW" << std::endl;
        return nullptr;
    }

    // set viewport
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);

    // set callback functions
	// moved to main()

    // 初始时捕获鼠标
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    return window;
}

constexpr GLfloat vertices[] = {
    -1.0,  1.0, // LU
    -1.0, -1.0, // LD
     1.0, -1.0, // RD
     1.0,  1.0  // RU
};

constexpr GLuint indices[] = {
    0, 1, 2,
    2, 3, 0
};

GLuint initRealTime(GLuint* VAO) {
    // init VAO
    glGenVertexArrays(1, VAO);
    glBindVertexArray(*VAO);

    // init VBO
    GLuint VBO;
    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof vertices, vertices, GL_STATIC_DRAW);

    GLuint EBO;
    glGenBuffers(1, &EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof indices, indices, GL_STATIC_DRAW);

    ShaderProgram shader_program;

    Shader vertex_shader(GL_VERTEX_SHADER);
    vertex_shader.compileFile("./shader.vert");
    shader_program.attachShader(vertex_shader);

    Shader fragment_shader(GL_FRAGMENT_SHADER);
    fragment_shader.compileFile("./shader.frag");
    shader_program.attachShader(fragment_shader);

    shader_program.link();

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (GLvoid*)0);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);

    return shader_program.getProgramId();
}

RTPipeline initRT(GLuint* VAO = nullptr) {
    ShaderProgram compute_program_obj;
    Shader compute_shader(GL_COMPUTE_SHADER);
    compute_shader.compileFile("./shader_rt.comp");
    compute_program_obj.attachShader(compute_shader);
    compute_program_obj.link();
    GLuint compute_program = compute_program_obj.getProgramId();

    ShaderProgram display_program_obj;

    // 顶点着色器（复用）
    Shader vertex_shader(GL_VERTEX_SHADER);
    vertex_shader.compileFile("./shader.vert");
    display_program_obj.attachShader(vertex_shader);

    // 片段着色器（新的显示着色器）
    Shader fragment_shader(GL_FRAGMENT_SHADER);
    fragment_shader.compileFile("./shader_rt.frag");
    display_program_obj.attachShader(fragment_shader);

    display_program_obj.link();
    GLuint display_program = display_program_obj.getProgramId();

    if (VAO) {
        glGenVertexArrays(1, VAO);
        glBindVertexArray(*VAO);

        GLuint VBO;
        glGenBuffers(1, &VBO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof vertices, vertices, GL_STATIC_DRAW);

        GLuint EBO;
        glGenBuffers(1, &EBO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof indices, indices, GL_STATIC_DRAW);

        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (GLvoid*)0);
        glEnableVertexAttribArray(0);

        glBindVertexArray(0);
    }

    return std::make_pair(compute_program, display_program);
}

void realTimeLoop(GLFWwindow* window, GLuint shader_program, GLuint VAO) {
    const GLint viewMatInv = glGetUniformLocation(shader_program, "view_inv");
    unsigned char frame_count = 0;
    for (double last_t = glfwGetTime(); !glfwWindowShouldClose(window);) {
        double t = glfwGetTime();
        if (!processInput(t - last_t))  // 处理按键输入，如果按了 enter 返回
            return;
        frame_count++;
        if (frame_count == 0)
            std::cout << "FPS: " << 1.0 / (t - last_t) << std::endl;
        last_t = t;

        if (mouseCaptured) {
            glfwSetCursorPos(window, 500, 500);
            lastX = 500;
            lastY = 500;
        }

        glClear(GL_COLOR_BUFFER_BIT);
        glUniformMatrix4fv(viewMatInv, 1, GL_FALSE, glm::value_ptr(camera.getInvViewMatrix()));

        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        glfwPollEvents();

        if (params_modified) {
            rendering_info.sendInfo();
			params_modified = false;
        }

        glfwSwapBuffers(window);
    }
}

// TODO view_inv 放进 uniform，等等
void rtLoop(GLFWwindow* window, GLuint compute_program, GLuint display_program,
    GLuint VAO, GLuint accumulation_texture, const RenderingInfo &rt_info) {

    int frame_count = 0;
    double start_time = glfwGetTime();
    const int DISPLAY_INTERVAL = 8; // 每8帧显示一次

    // === 预获取所有uniform locations ===
    // compute program
    glUseProgram(compute_program);
    const GLint frameIndexLoc = glGetUniformLocation(compute_program, "frameIndex");
    const GLint viewMatInv = glGetUniformLocation(compute_program, "view_inv");

    // display program  
    glUseProgram(display_program);
    GLint frameCountLoc = glGetUniformLocation(display_program, "frameCount");
    GLint texLoc = glGetUniformLocation(display_program, "accumulationTexture");

    // === 设置一次不变的uniform ===
    // 设置compute program的不变参数
    glUseProgram(compute_program);
    rt_info.sendInfo(); // power, maxIter, material等
	glUniformMatrix4fv(viewMatInv, 1, GL_FALSE, glm::value_ptr(camera.getInvViewMatrix()));

    // 设置display program的纹理uniform
    glUseProgram(display_program);
    glUniform1i(texLoc, 0);

    // === 主渲染循环 - 死循环直到关闭窗口 ===
    while (!glfwWindowShouldClose(window)) {
        // 计算阶段 - 使用compute program
        glUseProgram(compute_program);

        // 设置当前帧索引
        glUniform1i(frameIndexLoc, frame_count);

        // 绑定累积纹理
        glBindImageTexture(0, accumulation_texture, 0, GL_FALSE, 0,
            GL_READ_WRITE, GL_RGBA32F);

        // 执行计算着色器
        glDispatchCompute((WINDOW_WIDTH + 15) / 16, (WINDOW_HEIGHT + 15) / 16, 1);
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

        frame_count++;

        // 定期显示
        if (frame_count % DISPLAY_INTERVAL == 0) {
            // 切换到display program
            glClear(GL_COLOR_BUFFER_BIT);
            glUseProgram(display_program);

            // 传递当前总帧数
            glUniform1i(frameCountLoc, frame_count);

            // 绑定累积纹理
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, accumulation_texture);

            // 绘制全屏四边形
            glBindVertexArray(VAO);
            glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
            glBindVertexArray(0);

            // 显示
            glfwSwapBuffers(window);

            double current_time = glfwGetTime();
            double elapsed = current_time - start_time;
            double fps = frame_count / elapsed;

            std::cout << "累积帧数: " << frame_count
                << " | 时间: " << elapsed << "秒"
                << " | 平均FPS: " << fps << std::endl;

            // 换回compute program继续计算
            glUseProgram(compute_program);
        }

        glfwPollEvents();

        if (params_modified) {
            frame_count = 0;
			rt_info.sendInfo();
			params_modified = false;
        }
    }

    std::cout << "总累积帧数: " << frame_count << std::endl;
}

