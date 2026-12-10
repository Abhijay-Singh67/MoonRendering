#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <vector>
#include <ctime>
#include "camera.h"
#include "shader.h"
#include "stb_image_write.h"
#include <random>
#include "icosphere.h"
#include <cmath>
#include <algorithm>
#include "stb_image.h"

const int WINDOW_WIDTH = 1920;
const int WINDOW_HEIGHT = 1080;

Camera camera(glm::vec3(0.0f, 0.25f, 2.35f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, 0.0f);

float lastX = WINDOW_WIDTH / 2.0f;
float lastY = WINDOW_HEIGHT / 2.0f;
bool firstMouse = true;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

bool takeScreenshot = false;
bool pKeyWasPressed = false;
bool wireframe = false;
bool zKeyWasPressed = false;

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow* window);
void saveScreenshot(GLFWwindow* window);

float randomFloat(float min, float max) {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dist(min, max);
    return dist(gen);
}

glm::vec2 spherePointToUV(const glm::vec3& point) {
    glm::vec3 n = glm::normalize(point);
    const float twoPi = glm::two_pi<float>();
    const float pi    = glm::pi<float>();

    float u = 0.5f + std::atan2(n.z, n.x) / twoPi;
    float v = 0.5f + std::asin(std::clamp(n.y, -1.0f, 1.0f)) / pi;

    return glm::vec2(u, v);
}

void computeNormals(std::vector<glm::vec3>& vertices, std::vector<int>& indices){
    //Iterate over each triangle
    for(int i=0; i<indices.size(); i+=3){
        //Calculate normals and replace the placeholders
        glm::vec3 A = vertices[indices[i]*2];
        glm::vec3 B = vertices[indices[i+1]*2];
        glm::vec3 C = vertices[indices[i+2]*2];
        glm::vec3 normal = glm::normalize(glm::cross(B-A,C-A));
        vertices[indices[i]*2+1] += normal;
        vertices[indices[i+1]*2+1] += normal;
        vertices[indices[i+2]*2+1] += normal;
    }

    //Normalize the normals again
    for(int i=1; i<vertices.size(); i+=2){
        vertices[i] = glm::normalize(vertices[i]);
    }
}

float sampleHeightBilinear(const unsigned char* data, int w, int h, glm::vec2 uv){
    //Calculate fractional pixel coords
    float fx = uv.x*(w-1);
    float fy = uv.y*(h-1);

    int x0 = std::clamp((int)std::floorf(fx),0,w-1);
    int y0 = std::clamp((int)std::floorf(fy),0,h-1);
    int x1 = (x0+1)%w;
    int y1 = std::min(y0+1,h-1);

    float tx = fx - std::floor(fx);
    float ty = fy - std::floor(fy);

    float h00 = data[w*y0+x0]/255.0f;
    float h10 = data[w*y0+x1]/255.0f;
    float h01 = data[w*y1+x0]/255.0f;
    float h11 = data[w*y1+x1]/255.0f;

    float bottom = h00 + tx*(h10 - h00);
    float top = h01 + tx*(h11 - h01);
    float height = bottom + ty*(top - bottom);
    return height;
}

int main() {
    if (!glfwInit()) {
        std::cout << "Failed to initialize GLFW" << std::endl;
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "LearnOpenGL", NULL, NULL);
    if (window == NULL) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }

    //Make the Icosphere
    std::vector<glm::vec3> vertices;
    std::vector<int> indices;
    IcoSphere icos = IcoSphere(8);
    icos.data(vertices,indices);

    //Load the heightmap
    stbi_set_flip_vertically_on_load(true); // aligns v = 0 with South Pole, v = 1 with North Pole
    int width = 0, height = 0, channels = 0;
    unsigned char* heightData = stbi_load("moon_lora_dem.jpg", &width, &height, &channels, 1);

    if (!heightData) {
        std::cout << "Failed to load height map: " << stbi_failure_reason() << std::endl;
        glfwTerminate();
        return -1;
    }

    //Assign height using heightmap
    float baseRadius = 1.0f;
    float displacementScale = 0.045f;
    for(int i=0; i<vertices.size();i++){
        //Find the uv coords for each point
        glm::vec3 dir = glm::normalize(vertices[i]);
        glm::vec2 uv = spherePointToUV(dir);

        float elevation = sampleHeightBilinear(heightData,width,height,uv);
        vertices[i] = glm::normalize(dir)*(baseRadius + displacementScale*elevation);
    }

    stbi_image_free(heightData);

    computeNormals(vertices,indices);

    unsigned int vao, vbo, ibo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ibo);

    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 2*sizeof(glm::vec3), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 2*sizeof(glm::vec3), (void*)sizeof(glm::vec3));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);

    //Upload the moon texture
    unsigned int albedoTex;
    glGenTextures(1, &albedoTex);
    glBindTexture(GL_TEXTURE_2D, albedoTex);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_set_flip_vertically_on_load(true);
    int texW = 0, texH = 0, texChannels = 0;
    unsigned char* texData = stbi_load("moon_texture.jpg", &texW, &texH, &texChannels, 3);

    if (texData) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1); // prevents row-padding skew on non-multiple-of-4 widths
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, texW, texH, 0, GL_RGB, GL_UNSIGNED_BYTE, texData);
        glGenerateMipmap(GL_TEXTURE_2D);
        stbi_image_free(texData);
    } else {
        std::cout << "Failed to load albedo texture: " << stbi_failure_reason() << std::endl;
        glfwTerminate();
        return -1;
    }

    Shader shader("src/shader.vs", "src/shader.fs", false);

    glEnable(GL_DEPTH_TEST);
    lastFrame = static_cast<float>(glfwGetTime());

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        glfwPollEvents();
        processInput(window);

        glClearColor(0.02f, 0.02f, 0.035f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        if (w > 0 && h > 0) { // skip drawing when minimized
            shader.use();
            glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom),
                static_cast<float>(w) / static_cast<float>(h), 0.1f, 100.0f);
            glm::mat4 model = glm::rotate(glm::mat4(1.0f), glm::radians(23.0f), glm::vec3(0.0f, 0.0f, 1.0f));
            shader.setMat4("projection", projection);
            shader.setMat4("view", camera.GetViewMatrix());
            shader.setMat4("model",model);
            shader.setVec3("viewPos",camera.Position);
            shader.setFloat("intensity",1.0f);
            shader.setInt("albedoMap",0);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, albedoTex);
            glBindVertexArray(vao);
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, (void*)0);
            if (takeScreenshot) saveScreenshot(window);
        }
        takeScreenshot = false;

        glfwSwapBuffers(window);
    }

    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &vbo);
    glDeleteBuffers(1, &ibo);
    glDeleteTextures(1, &albedoTex);
    glfwTerminate();
    return 0;
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void processInput(GLFWwindow* window) {
    bool zKeyIsPressed = (glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS);
    if (zKeyIsPressed && !zKeyWasPressed) wireframe = !wireframe;
    zKeyWasPressed = zKeyIsPressed;

    bool pKeyIsPressed = (glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS);
    if (pKeyIsPressed && !pKeyWasPressed) takeScreenshot = true;
    pKeyWasPressed = pKeyIsPressed;

    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard(FORWARD, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard(BACKWARD, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard(LEFT, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard(RIGHT, deltaTime);
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn) {
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

void saveScreenshot(GLFWwindow* window) {
    int w, h;
    glfwGetFramebufferSize(window, &w, &h);

    std::vector<unsigned char> pixels(w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    char name[64];
    std::time_t t = std::time(nullptr);
    std::strftime(name, sizeof(name), "screenshot_%Y%m%d_%H%M%S.png", std::localtime(&t));

    stbi_flip_vertically_on_write(1);
    if (stbi_write_png(name, w, h, 3, pixels.data(), w * 3))
        std::cout << "Saved " << name << std::endl;
    else
        std::cout << "Failed to save screenshot" << std::endl;
}