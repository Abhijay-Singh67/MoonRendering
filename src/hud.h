#ifndef HUD_H
#define HUD_H

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <vector>
#include <cstdint>

class HudRenderer {
private:
    unsigned int vao = 0, vbo = 0, fontTex = 0, shaderProgram = 0;

    // 8x8 bitmap glyphs for ASCII 32 (' ') through 122 ('z')
    static const uint8_t* getGlyph(char c) {
        static const uint8_t empty[8] = {0,0,0,0,0,0,0,0};
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A'); // uppercase glyphs

        switch (c) {
            case ' ': { static const uint8_t g[8]={0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}; return g; }
            case '!': { static const uint8_t g[8]={0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00}; return g; }
            case '(': { static const uint8_t g[8]={0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00}; return g; }
            case ')': { static const uint8_t g[8]={0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00}; return g; }
            case '+': { static const uint8_t g[8]={0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00}; return g; }
            case '-': { static const uint8_t g[8]={0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}; return g; }
            case '.': { static const uint8_t g[8]={0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}; return g; }
            case '/': { static const uint8_t g[8]={0x06,0x0C,0x18,0x30,0x60,0x40,0x00,0x00}; return g; }
            case ':': { static const uint8_t g[8]={0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00}; return g; }
            case '[': { static const uint8_t g[8]={0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00}; return g; }
            case ']': { static const uint8_t g[8]={0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00}; return g; }
            case '|': { static const uint8_t g[8]={0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00}; return g; }
            case '0': { static const uint8_t g[8]={0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00}; return g; }
            case '1': { static const uint8_t g[8]={0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}; return g; }
            case '2': { static const uint8_t g[8]={0x3C,0x66,0x06,0x0C,0x18,0x30,0x7E,0x00}; return g; }
            case '3': { static const uint8_t g[8]={0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00}; return g; }
            case '4': { static const uint8_t g[8]={0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00}; return g; }
            case '5': { static const uint8_t g[8]={0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00}; return g; }
            case '6': { static const uint8_t g[8]={0x1C,0x30,0x60,0x7C,0x66,0x66,0x3C,0x00}; return g; }
            case '7': { static const uint8_t g[8]={0x7E,0x66,0x06,0x0C,0x18,0x18,0x18,0x00}; return g; }
            case '8': { static const uint8_t g[8]={0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00}; return g; }
            case '9': { static const uint8_t g[8]={0x3C,0x66,0x66,0x3E,0x06,0x0C,0x38,0x00}; return g; }
            case 'A': { static const uint8_t g[8]={0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x00}; return g; }
            case 'B': { static const uint8_t g[8]={0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00}; return g; }
            case 'C': { static const uint8_t g[8]={0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00}; return g; }
            case 'D': { static const uint8_t g[8]={0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00}; return g; }
            case 'E': { static const uint8_t g[8]={0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0x00}; return g; }
            case 'F': { static const uint8_t g[8]={0x7E,0x60,0x60,0x78,0x60,0x60,0x60,0x00}; return g; }
            case 'G': { static const uint8_t g[8]={0x3C,0x66,0x60,0x6E,0x66,0x66,0x3E,0x00}; return g; }
            case 'H': { static const uint8_t g[8]={0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00}; return g; }
            case 'I': { static const uint8_t g[8]={0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}; return g; }
            case 'J': { static const uint8_t g[8]={0x1E,0x0C,0x0C,0x0C,0x0C,0x6C,0x38,0x00}; return g; }
            case 'K': { static const uint8_t g[8]={0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00}; return g; }
            case 'L': { static const uint8_t g[8]={0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00}; return g; }
            case 'M': { static const uint8_t g[8]={0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00}; return g; }
            case 'N': { static const uint8_t g[8]={0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00}; return g; }
            case 'O': { static const uint8_t g[8]={0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}; return g; }
            case 'P': { static const uint8_t g[8]={0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00}; return g; }
            case 'Q': { static const uint8_t g[8]={0x3C,0x66,0x66,0x66,0x6A,0x6C,0x36,0x00}; return g; }
            case 'R': { static const uint8_t g[8]={0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0x00}; return g; }
            case 'S': { static const uint8_t g[8]={0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00}; return g; }
            case 'T': { static const uint8_t g[8]={0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00}; return g; }
            case 'U': { static const uint8_t g[8]={0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}; return g; }
            case 'V': { static const uint8_t g[8]={0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00}; return g; }
            case 'W': { static const uint8_t g[8]={0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00}; return g; }
            case 'X': { static const uint8_t g[8]={0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00}; return g; }
            case 'Y': { static const uint8_t g[8]={0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00}; return g; }
            case 'Z': { static const uint8_t g[8]={0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00}; return g; }
            default:  return empty;
        }
    }

public:
    void init() {
        const char* vsSrc = R"(
            #version 330 core
            layout (location = 0) in vec2 aPos;
            layout (location = 1) in vec2 aUV;
            out vec2 vUV;
            uniform mat4 uProj;
            void main() {
                vUV = aUV;
                gl_Position = uProj * vec4(aPos, 0.0, 1.0);
            }
        )";

        const char* fsSrc = R"(
            #version 330 core
            in vec2 vUV;
            out vec4 fragColor;
            uniform sampler2D uFont;
            uniform vec4 uColor;
            uniform bool uSolid;
            void main() {
                if (uSolid) {
                    fragColor = uColor;
                } else {
                    float a = texture(uFont, vUV).r;
                    if (a < 0.5) discard;
                    fragColor = vec4(uColor.rgb, uColor.a * a);
                }
            }
        )";

        unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vs, 1, &vsSrc, nullptr);
        glCompileShader(vs);

        unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fs, 1, &fsSrc, nullptr);
        glCompileShader(fs);

        shaderProgram = glCreateProgram();
        glAttachShader(shaderProgram, vs);
        glAttachShader(shaderProgram, fs);
        glLinkProgram(shaderProgram);
        glDeleteShader(vs);
        glDeleteShader(fs);

        // Pack 96 ASCII chars (32..127) into a 768x8 single-channel atlas
        std::vector<uint8_t> atlas(96 * 8 * 8, 0);
        for (int ch = 32; ch < 128; ++ch) {
            const uint8_t* glyph = getGlyph(static_cast<char>(ch));
            int colOffset = (ch - 32) * 8;
            for (int row = 0; row < 8; ++row) {
                for (int bit = 0; bit < 8; ++bit) {
                    if (glyph[row] & (1 << (7 - bit))) {
                        atlas[row * (96 * 8) + colOffset + bit] = 255;
                    }
                }
            }
        }

        glGenTextures(1, &fontTex);
        glBindTexture(GL_TEXTURE_2D, fontTex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, 96 * 8, 8, 0, GL_RED, GL_UNSIGNED_BYTE, atlas.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, 6 * 4 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
    }

    void drawRect(float x, float y, float w, float h, glm::vec4 color, int screenW, int screenH) {
        glUseProgram(shaderProgram);
        glm::mat4 proj = glm::ortho(0.0f, static_cast<float>(screenW), static_cast<float>(screenH), 0.0f);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
        glUniform4fv(glGetUniformLocation(shaderProgram, "uColor"), 1, glm::value_ptr(color));
        glUniform1i(glGetUniformLocation(shaderProgram, "uSolid"), 1);

        float quad[6][4] = {
            {x,     y,     0.0f, 0.0f},
            {x,     y + h, 0.0f, 1.0f},
            {x + w, y + h, 1.0f, 1.0f},
            {x,     y,     0.0f, 0.0f},
            {x + w, y + h, 1.0f, 1.0f},
            {x + w, y,     1.0f, 0.0f}
        };

        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(quad), quad);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

    void drawText(const std::string& text, float x, float y, float scale, glm::vec4 color, int screenW, int screenH) {
        glUseProgram(shaderProgram);
        glm::mat4 proj = glm::ortho(0.0f, static_cast<float>(screenW), static_cast<float>(screenH), 0.0f);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
        glUniform4fv(glGetUniformLocation(shaderProgram, "uColor"), 1, glm::value_ptr(color));
        glUniform1i(glGetUniformLocation(shaderProgram, "uSolid"), 0);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, fontTex);
        glUniform1i(glGetUniformLocation(shaderProgram, "uFont"), 0);

        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);

        float advance = 9.0f * scale; // 8px glyph + 1px spacing
        float glyphW = 8.0f * scale;
        float glyphH = 8.0f * scale;

        for (size_t i = 0; i < text.size(); ++i) {
            int code = static_cast<unsigned char>(text[i]);
            if (code < 32 || code >= 128) code = 32;
            float u0 = static_cast<float>((code - 32) * 8) / (96.0f * 8.0f);
            float u1 = static_cast<float>((code - 31) * 8) / (96.0f * 8.0f);

            float cx = x + i * advance;
            float quad[6][4] = {
                {cx,          y,          u0, 0.0f},
                {cx,          y + glyphH, u0, 1.0f},
                {cx + glyphW, y + glyphH, u1, 1.0f},
                {cx,          y,          u0, 0.0f},
                {cx + glyphW, y + glyphH, u1, 1.0f},
                {cx + glyphW, y,          u1, 0.0f}
            };
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(quad), quad);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        glBindVertexArray(0);
    }

    void cleanup() {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteTextures(1, &fontTex);
        glDeleteProgram(shaderProgram);
    }
};

#endif