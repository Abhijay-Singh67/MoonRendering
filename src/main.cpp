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
#include "perlin.h"
#include "glb_loader.h"
#include <deque>

const int WINDOW_WIDTH = 1920;
const int WINDOW_HEIGHT = 1080;

Camera camera(glm::vec3(0.0f, 0.0f, 1250.0f),glm::vec3(0.0f, 1.0f, 0.0f),-90.0f,0.0f);

float lastX = WINDOW_WIDTH / 2.0f;
float lastY = WINDOW_HEIGHT / 2.0f;
bool firstMouse = true;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

bool takeScreenshot = false;
bool pKeyWasPressed = false;
bool wireframe = false;
bool zKeyWasPressed = false;

// Off-screen HDR render target for post-processing
unsigned int sceneFBO = 0, sceneColorTex = 0, sceneDepthTex = 0;
int fboW = 0, fboH = 0;

void createSceneTargets(int w, int h) {
    if (sceneFBO) {
        glDeleteFramebuffers(1, &sceneFBO);
        glDeleteTextures(1, &sceneColorTex);
        glDeleteTextures(1, &sceneDepthTex);
    }
    glGenFramebuffers(1, &sceneFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);

    // HDR colour: values above 1.0 survive until tonemapping
    glGenTextures(1, &sceneColorTex);
    glBindTexture(GL_TEXTURE_2D, sceneColorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColorTex, 0);

    // Depth as a texture so the post pass can draw the sky and distance haze
    glGenTextures(1, &sceneDepthTex);
    glBindTexture(GL_TEXTURE_2D, sceneDepthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sceneDepthTex, 0);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cout << "Scene framebuffer is incomplete" << std::endl;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    fboW = w;
    fboH = h;
}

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
    //Clear the placeholder normals first, otherwise the original sphere normal
    //is mixed into the result and softens the terrain shading
    for(int i=1; i<vertices.size(); i+=2){
        vertices[i] = glm::vec3(0.0f);
    }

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


// Critically damped spring (same idea as Unity's SmoothDamp).
// Moves `current` towards `target` with a smooth, continuous velocity.
float smoothDamp(float current, float target, float& velocity,
                 float smoothTime, float maxSpeed, float dt)
{
    smoothTime = std::max(0.0001f, smoothTime);
    float omega = 2.0f / smoothTime;
    float x = omega * dt;
    float expo = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);

    float change = current - target;
    float maxChange = maxSpeed * smoothTime;
    change = std::clamp(change, -maxChange, maxChange);
    float clampedTarget = current - change;

    float temp = (velocity + omega * change) * dt;
    velocity = (velocity - omega * temp) * expo;
    float result = clampedTarget + (change + temp) * expo;

    // Don't overshoot
    if ((target - current > 0.0f) == (result > target)) {
        result = target;
        velocity = 0.0f;
    }
    return result;
}

float fbm(glm::vec3 p, int octaves,
          float lacunarity,
          float persistence, PerlinNoise3D& perlin)
{
    float total = 0.0f;
    float amplitude = 1.0f;
    float frequency = 1.0f;
    float maxAmplitude = 0.0f;

    for (int i = 0; i < octaves; i++)
    {
        total += amplitude * perlin.evaluate(p.x*frequency,p.y*frequency,p.z*frequency);

        maxAmplitude += amplitude;

        amplitude *= persistence;
        frequency *= lacunarity;
    }

    return total / maxAmplitude;
}

// Ridged multifractal: turns the smooth hills of Perlin noise into sharp
// crests. Finer octaves are weighted by the previous octave, so the detail
// gathers on the ridges and the valleys stay smooth.
// Assumes perlin.evaluate() returns values around [-1, 1]. If yours returns
// [0, 1], use  n = n * 2.0f - 1.0f  before the abs().
float ridgedFbm(glm::vec3 p, int octaves, float lacunarity,
                float gain, PerlinNoise3D& perlin)
{
    float sum = 0.0f;
    float amplitude = 0.5f;
    float frequency = 1.0f;
    float weight = 1.0f;
    float norm = 0.0f;

    for (int i = 0; i < octaves; i++)
    {
        float n = perlin.evaluate(p.x*frequency, p.y*frequency, p.z*frequency);
        n = 1.0f - std::abs(n);   // sharp crease where the noise crosses zero
        n *= n;                   // sharpen the crest
        n *= weight;              // put detail on the ridges, not in the valleys
        weight = std::clamp(n * 2.0f, 0.0f, 1.0f);

        sum += n * amplitude;
        norm += amplitude;

        amplitude *= gain;
        frequency *= lacunarity;
    }

    return sum / norm;
}

// Raw terrain height for a unit direction on the sphere.
// < 0 means ocean, > 0 means land (normalized later so the tallest peak = 1).
float terrainHeight(glm::vec3 dir, PerlinNoise3D& perlin)
{
    // 1. Domain warp: bends coastlines and mountain ranges so they look natural
    glm::vec3 warp(
        fbm(dir*2.0f + glm::vec3(13.1f, 0.0f, 0.0f), 3, 2.0f, 0.5f, perlin),
        fbm(dir*2.0f + glm::vec3(0.0f, 27.7f, 0.0f), 3, 2.0f, 0.5f, perlin),
        fbm(dir*2.0f + glm::vec3(0.0f, 0.0f, 41.3f), 3, 2.0f, 0.5f, perlin));
    glm::vec3 p = dir + warp*0.35f;

    // 2. Continents: low frequency, decides land vs ocean
    float continent = fbm(p*1.3f, 5, 2.0f, 0.5f, perlin) + 0.04f; // raise the bias for more land
    if (continent < 0.0f) return continent;

    float inland = glm::smoothstep(0.0f, 0.12f, continent); // 0 at the coast, 1 inland

    // 3. Rolling hills on all land
    float hills = fbm(p*8.0f, 4, 2.0f, 0.5f, perlin)*0.5f + 0.5f;

    // 4. Mountain ranges, only where a second low-frequency noise is high
    float rangeMask = glm::smoothstep(-0.05f, 0.2f,
        fbm(p*2.2f + glm::vec3(7.7f, 3.3f, 1.1f), 3, 2.0f, 0.5f, perlin));
    float mountains = ridgedFbm(p*5.0f, 7, 2.1f, 0.5f, perlin);
    mountains = std::pow(mountains, 1.5f); // taller, sharper peaks and wider valleys

    return continent*0.3f + hills*0.06f*inland + mountains*rangeMask*inland;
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
    glfwSwapInterval(1); // vsync: steady frame pacing, less visible stutter
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    // Mouse look is off: the chase camera follows the plane
    glfwSetScrollCallback(window, scroll_callback);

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

    //Generate Perlin Noise
    PerlinNoise3D perlin = PerlinNoise3D();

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
    float baseRadius = 1000.0f;
    float displacementScale = 70.0f; // height of the tallest peak in world units (was 18)

    //Pass 1: raw heights
    std::vector<float> rawHeights(vertices.size()/2);
    float maxHeight = 0.0f;
    for(size_t i=0; i<vertices.size(); i+=2){
        glm::vec3 dir = glm::normalize(vertices[i]);
        float h = terrainHeight(dir, perlin);
        rawHeights[i/2] = h;
        maxHeight = std::max(maxHeight, h);
    }
    if (maxHeight <= 0.0f) maxHeight = 1.0f;

    //Pass 2: normalize so the land runs from 0 (coast) to 1 (highest peak),
    //and flatten the ocean just below sea level
    for(size_t i=0; i<vertices.size(); i+=2){
        glm::vec3 dir = glm::normalize(vertices[i]);
        float h = rawHeights[i/2];
        float elevation = (h < 0.0f) ? -0.003f : h / maxHeight;
        vertices[i] = dir*(baseRadius + displacementScale*elevation);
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
    Shader planeShader("src/plane.vs", "src/plane.fs", false);
    Shader smokeShader("src/smoke.vs", "src/smoke.fs", false);
    Shader postShader("src/post.vs", "src/post.fs", false);

    // Empty VAO: the post pass draws one fullscreen triangle built from gl_VertexID
    unsigned int postVAO;
    glGenVertexArrays(1, &postVAO);

    const glm::vec3 sunDir = glm::normalize(glm::vec3(0.85f, 0.35f, 0.45f));

    // Colour grading controls
    float exposure   = 1.0f;
    float saturation = 1.15f;
    float contrast   = 1.06f;
    float vignette   = 0.35f;
    float fogDensity = 0.0006f;

    // The planet's tilt is fixed, so build its model matrix once
    glm::mat4 planetModel = glm::rotate(glm::mat4(1.0f), glm::radians(23.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    glm::mat3 worldToPlanet = glm::transpose(glm::mat3(planetModel));

    // Exact terrain radius under a world-space direction (same maths as the mesh)
    auto groundRadius = [&](glm::vec3 worldDir) {
        glm::vec3 d = glm::normalize(worldToPlanet * worldDir);
        float hRaw = terrainHeight(d, perlin);
        float e = (hRaw < 0.0f) ? -0.003f : hRaw / maxHeight;
        return baseRadius + displacementScale * e;
    };

    // ======================= Plane setup =======================
    // ---- Flight settings ----
    float planeLength   = 6.0f;   // SIZE of the plane in world units (was 3). Camera scales with it.
    float planeSpeed    = 60.0f;  // units per second
    float clearance     = 12.0f;  // preferred height above the terrain
    float minClearance  = 4.0f;   // hard limit: never closer to the ground than this
    float maxClimbRate  = 40.0f;  // units per second it can climb or descend
    float altitudeSmoothTime = 0.5f; // seconds; higher = gentler height changes
    float lookAheadDist = 200.0f; // how far ahead it scans for mountains
    float sampleStep    = 4.0f;   // about the mesh's vertex spacing, so no peak is skipped
    float maxBankDeg    = 40.0f;  // how far it leans in a turn
    float maxTurnRate   = 0.9f;   // radians per second at full bank
    // glTF models face +Z. If yours flies sideways or backwards, try 90, -90 or 180.
    float modelYawOffsetDeg = 0.0f;

    // ---- Chase camera settings ----
    // Fixed distances: a bigger planeLength now really looks bigger on screen.
    float camDistance = 24.0f;
    float camHeight   = 7.0f;

    GLBModel planeModel;
    if (!planeModel.load("plane.glb") || planeModel.allPositions.empty()) {
        std::cout << "Failed to load plane.glb" << std::endl;
        glfwTerminate();
        return -1;
    }

    // Centre and scale the model, and find its wingtips from the actual vertices
    glm::mat4 yawFix = glm::rotate(glm::mat4(1.0f), glm::radians(modelYawOffsetDeg), glm::vec3(0, 1, 0));
    glm::vec3 bMin(1e9f), bMax(-1e9f);
    glm::vec3 leftTip(-1e9f), rightTip(1e9f);
    for (const glm::vec3& p0 : planeModel.allPositions) {
        glm::vec3 p = glm::vec3(yawFix * glm::vec4(p0, 1.0f));
        bMin = glm::min(bMin, p);
        bMax = glm::max(bMax, p);
        if (p.x > leftTip.x)  leftTip = p;   // +X is the plane's left with +Z forward, +Y up
        if (p.x < rightTip.x) rightTip = p;
    }
    glm::vec3 modelCenter = (bMin + bMax) * 0.5f;
    glm::vec3 extent = bMax - bMin;
    float modelScale = planeLength / std::max(extent.x, extent.z);
    std::cout << "[Plane] meshes: " << planeModel.meshes.size()
              << "  model size (x,y,z): " << extent.x << ", " << extent.y << ", " << extent.z
              << "  scale: " << modelScale << std::endl;
    glm::mat4 modelFix = glm::scale(glm::mat4(1.0f), glm::vec3(modelScale))
                       * glm::translate(glm::mat4(1.0f), -modelCenter)
                       * yawFix;
    glm::vec3 wingtipLocal[2] = { (leftTip - modelCenter) * modelScale,
                                  (rightTip - modelCenter) * modelScale };

    // ---- Flight state ----
    glm::vec3 planeUp      = glm::normalize(glm::vec3(0.0f, 0.0f, 1.0f)); // direction from planet centre
    glm::vec3 planeForward = glm::vec3(1.0f, 0.0f, 0.0f);                 // tangent heading
    float planeRadius = groundRadius(planeUp) + clearance;
    float bank = 0.0f;   // radians, positive = banking right
    float pitch = 0.0f;  // radians, positive = nose up
    float altitudeVelocity = 0.0f; // smoothed vertical speed, also drives the nose pitch
    glm::vec3 camPos = planeUp * planeRadius - planeForward * camDistance + planeUp * camHeight;
    glm::vec3 camForward = planeForward; // smoothed camera orientation
    glm::vec3 camUpSmooth = planeUp;
    float camLift = 0.0f;                // extra height when the camera would hit terrain

    // ---- Smoke trails ----
    struct TrailPoint { glm::vec3 pos; float age; };
    std::deque<TrailPoint> trails[2];
    float trailLifetime = 3.5f;

    unsigned int smokeVAO, smokeVBO;
    glGenVertexArrays(1, &smokeVAO);
    glGenBuffers(1, &smokeVBO);
    glBindVertexArray(smokeVAO);
    glBindBuffer(GL_ARRAY_BUFFER, smokeVBO);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);                    // position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));  // side -1..1
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(4 * sizeof(float)));  // life 0..1
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
    std::vector<float> smokeVerts;

    lastFrame = static_cast<float>(glfwGetTime());

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;
        float dt = std::min(deltaTime, 0.05f); // avoid huge jumps after a stall

        glfwPollEvents();
        processInput(window);

        // ======================= Flight update =======================
        float turnInput = 0.0f;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) turnInput -= 1.0f;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) turnInput += 1.0f;

        // Bank eases towards the target lean; turning follows the bank like a real plane
        float targetBank = turnInput * glm::radians(maxBankDeg);
        bank += (targetBank - bank) * (1.0f - std::exp(-dt * 3.0f));
        float yawRate = maxTurnRate * (bank / glm::radians(maxBankDeg));
        planeForward = glm::angleAxis(-yawRate * dt, planeUp) * planeForward;

        // Fly forward along the sphere: rotate position and heading together
        glm::vec3 moveAxis = glm::normalize(glm::cross(planeUp, planeForward));
        glm::quat move = glm::angleAxis(planeSpeed * dt / planeRadius, moveAxis);
        planeUp = glm::normalize(move * planeUp);
        planeForward = move * planeForward;
        planeForward = glm::normalize(planeForward - glm::dot(planeForward, planeUp) * planeUp);

        // ---- Follow the terrain ----
        // For every point ahead: how high must we be NOW to clear it, given we can
        // only climb at maxClimbRate before we get there? Far peaks need less height now.
        // Three lanes (centre and both wingtips) so a peak beside the path is not missed.
        // Points behind the plane keep the chase camera out of the slope we just passed.
        glm::vec3 leftNow = glm::cross(planeUp, planeForward);
        const float lanes[3] = { 0.0f, planeLength * 0.6f, -planeLength * 0.6f };
        float targetRadius = 0.0f;
        for (float d = -camDistance; d <= lookAheadDist; d += sampleStep) {
            for (float lane : lanes) {
                glm::vec3 dir = glm::normalize(planeUp * planeRadius + planeForward * d + leftNow * lane);
                float need;
                if (d < 0.0f)  // behind: only the camera's clearance matters
                    need = groundRadius(dir) + 3.0f - camHeight;
                else
                    need = groundRadius(dir) + clearance - maxClimbRate * (d / planeSpeed);
                targetRadius = std::max(targetRadius, need);
            }
        }

        // Critically damped spring: smooth position AND smooth vertical speed (no jitter)
        planeRadius = smoothDamp(planeRadius, targetRadius, altitudeVelocity,
                                 altitudeSmoothTime, maxClimbRate * 1.5f, dt);

        // Safety net, should rarely trigger
        float floorRadius = groundRadius(planeUp) + minClearance;
        if (planeRadius < floorRadius) {
            planeRadius = floorRadius;
            altitudeVelocity = std::max(altitudeVelocity, 0.0f);
        }

        // Nose follows the smoothed climb/descent
        float targetPitch = std::clamp(std::atan2(altitudeVelocity, planeSpeed), glm::radians(-25.0f), glm::radians(25.0f));
        pitch += (targetPitch - pitch) * (1.0f - std::exp(-dt * 6.0f));

        // Small idle wobble so it feels like it is flying through air
        float wobbleRoll  = glm::radians(3.0f) * std::sin(currentFrame * 0.7f)
                          + glm::radians(1.5f) * std::sin(currentFrame * 1.9f);
        float wobblePitch = glm::radians(2.0f) * std::sin(currentFrame * 0.5f);

        // Build the plane's world matrix: model +X = left, +Y = up, +Z = forward
        glm::vec3 planePos = planeUp * planeRadius;
        glm::vec3 planeLeft = glm::cross(planeUp, planeForward);
        glm::mat4 planeWorld(1.0f);
        planeWorld[0] = glm::vec4(planeLeft, 0.0f);
        planeWorld[1] = glm::vec4(planeUp, 0.0f);
        planeWorld[2] = glm::vec4(planeForward, 0.0f);
        planeWorld[3] = glm::vec4(planePos, 1.0f);
        planeWorld = glm::rotate(planeWorld, bank + wobbleRoll, glm::vec3(0, 0, 1));
        planeWorld = glm::rotate(planeWorld, -(pitch + wobblePitch), glm::vec3(1, 0, 0));
        glm::mat4 planeMatrix = planeWorld * modelFix;

        // Chase camera: position is locked to the plane, only its ORIENTATION is smoothed.
        // (Smoothing the position of a fast-moving target lags and stutters with frame time.)
        camForward  = glm::normalize(glm::mix(camForward,  planeForward, 1.0f - std::exp(-dt * 4.0f)));
        camUpSmooth = glm::normalize(glm::mix(camUpSmooth, planeUp,      1.0f - std::exp(-dt * 8.0f)));
        camPos = planePos - camForward * camDistance + camUpSmooth * camHeight;

        // Keep the camera out of the terrain: rises at once if needed, settles back smoothly
        float camR = glm::length(camPos);
        float neededLift = std::max(0.0f, groundRadius(camPos / camR) + 3.0f - camR);
        camLift += (neededLift - camLift) * (1.0f - std::exp(-dt * 3.0f));
        camLift = std::max(camLift, neededLift);
        camPos += (camPos / camR) * camLift;

        glm::vec3 camUp = glm::angleAxis(bank * 0.3f, camForward) * camUpSmooth;
        glm::mat4 view = glm::lookAt(camPos, planePos + planeForward * planeLength * 2.0f, camUp);

        // ======================= Smoke trail update =======================
        for (int t = 0; t < 2; t++) {
            for (auto& p : trails[t]) p.age += dt;
            while (!trails[t].empty() && trails[t].front().age > trailLifetime) trails[t].pop_front();
            glm::vec3 tip = glm::vec3(planeMatrix * glm::vec4(wingtipLocal[t], 1.0f));
            trails[t].push_back({ tip, 0.0f });
        }

        // Build camera-facing ribbons: two vertices per trail point
        smokeVerts.clear();
        int trailFirst[2], trailCount[2];
        for (int t = 0; t < 2; t++) {
            trailFirst[t] = static_cast<int>(smokeVerts.size() / 5);
            const auto& tr = trails[t];
            for (size_t i = 0; i < tr.size(); i++) {
                glm::vec3 prev = tr[i == 0 ? 0 : i - 1].pos;
                glm::vec3 next = tr[i + 1 < tr.size() ? i + 1 : i].pos;
                glm::vec3 dir = next - prev;
                if (glm::length(dir) < 1e-5f) dir = planeForward;
                glm::vec3 side = glm::cross(dir, camPos - tr[i].pos);
                float sl = glm::length(side);
                side = (sl > 1e-6f) ? side / sl : planeLeft;

                float life = tr[i].age / trailLifetime;
                float width = (0.06f + 0.5f * std::pow(life, 0.6f)) * planeLength; // spreads out as it ages
                for (int s = -1; s <= 1; s += 2) {
                    glm::vec3 v = tr[i].pos + side * (width * s);
                    smokeVerts.insert(smokeVerts.end(), { v.x, v.y, v.z, (float)s, life });
                }
            }
            trailCount[t] = static_cast<int>(smokeVerts.size() / 5) - trailFirst[t];
        }

        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        if (w > 0 && h > 0) { // skip drawing when minimized
            if (w != fboW || h != fboH) createSceneTargets(w, h);

            glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom),
                static_cast<float>(w) / static_cast<float>(h), 0.5f, 10000.0f);

            // ---------- Pass 1: render into the HDR target ----------
            glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
            glViewport(0, 0, w, h);
            glEnable(GL_DEPTH_TEST);
            glClearColor(0.0f, 0.0f, 0.0f, 0.0f); // alpha 0 = sky, used by the post pass
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

            // Planet
            shader.use();
            shader.setVec3("sunDir", sunDir);
            shader.setMat4("projection", projection);
            shader.setMat4("view", view);
            shader.setMat4("model", planetModel);
            shader.setVec3("viewPos", camPos);
            shader.setFloat("intensity", 1.0f);
            shader.setInt("albedoMap", 0);
            shader.setFloat("baseRadius", baseRadius);
            shader.setFloat("displacementScale", displacementScale);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, albedoTex);
            glBindVertexArray(vao);
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, (void*)0);

            // Plane
            planeShader.use();
            planeShader.setMat4("projection", projection);
            planeShader.setMat4("view", view);
            planeShader.setVec3("sunDir", sunDir);
            planeShader.setVec3("viewPos", camPos);
            planeShader.setVec3("upDir", planeUp);
            planeShader.setInt("albedoMap", 0);
            for (const GLBMesh& mesh : planeModel.meshes) {
                planeShader.setMat4("model", planeMatrix * mesh.modelMatrix);
                planeShader.setInt("hasTexture", mesh.albedoTex != 0 ? 1 : 0);
                planeShader.setVec3("baseColorFactor", glm::vec3(mesh.baseColorFactor));
                mesh.draw();
            }

            // Smoke (transparent, drawn last, does not write depth)
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            glEnable(GL_BLEND);
            // Colour blends normally; alpha accumulates coverage so the sky shows through correctly
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            smokeShader.use();
            smokeShader.setMat4("projection", projection);
            smokeShader.setMat4("view", view);
            glBindVertexArray(smokeVAO);
            glBindBuffer(GL_ARRAY_BUFFER, smokeVBO);
            glBufferData(GL_ARRAY_BUFFER, smokeVerts.size() * sizeof(float), smokeVerts.data(), GL_STREAM_DRAW);
            for (int t = 0; t < 2; t++)
                if (trailCount[t] >= 4) glDrawArrays(GL_TRIANGLE_STRIP, trailFirst[t], trailCount[t]);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);

            // ---------- Pass 2: sky, haze, tonemapping and grading to the screen ----------
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, w, h);
            glDisable(GL_DEPTH_TEST);

            postShader.use();
            postShader.setInt("sceneTex", 0);
            postShader.setInt("depthTex", 1);
            postShader.setMat4("invProjection", glm::inverse(projection));
            postShader.setMat4("invView", glm::inverse(view));
            postShader.setVec3("cameraPos", camPos);
            postShader.setVec3("sunDir", sunDir);
            postShader.setFloat("exposure", exposure);
            postShader.setFloat("saturation", saturation);
            postShader.setFloat("contrast", contrast);
            postShader.setFloat("vignetteStrength", vignette);
            postShader.setFloat("fogDensity", fogDensity);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, sceneColorTex);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, sceneDepthTex);
            glBindVertexArray(postVAO);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glActiveTexture(GL_TEXTURE0);

            if (takeScreenshot) saveScreenshot(window); // captures the final graded image
        }
        takeScreenshot = false;

        glfwSwapBuffers(window);
    }

    planeModel.cleanup();
    glDeleteVertexArrays(1, &smokeVAO);
    glDeleteBuffers(1, &smokeVBO);

    glDeleteVertexArrays(1, &postVAO);
    glDeleteFramebuffers(1, &sceneFBO);
    glDeleteTextures(1, &sceneColorTex);
    glDeleteTextures(1, &sceneDepthTex);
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

    // A / D steering is read in the main loop (flight update)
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