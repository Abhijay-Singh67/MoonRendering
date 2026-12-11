#ifndef PERLIN_H
#define PERLIN_H

#include<vector>
#include<random>
#include<algorithm>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class PerlinNoise3D{
    private:
        std::vector<int> perm;
        std::vector<glm::vec3> g = {
            // 6 Face centers (length 1)
            glm::vec3( 1,  0,  0), glm::vec3(-1,  0,  0),
            glm::vec3( 0,  1,  0), glm::vec3( 0, -1,  0),
            glm::vec3( 0,  0,  1), glm::vec3( 0,  0, -1),

            // 12 Edge midpoints (length sqrt(2))
            glm::vec3( 1,  1,  0), glm::vec3(-1,  1,  0), glm::vec3( 1, -1,  0), glm::vec3(-1, -1,  0),
            glm::vec3( 1,  0,  1), glm::vec3(-1,  0,  1), glm::vec3( 1,  0, -1), glm::vec3(-1,  0, -1),
            glm::vec3( 0,  1,  1), glm::vec3( 0, -1,  1), glm::vec3( 0,  1, -1), glm::vec3( 0, -1, -1),

            // 8 Corners (length sqrt(3))
            glm::vec3( 1,  1,  1), glm::vec3(-1,  1,  1), glm::vec3( 1, -1,  1), glm::vec3(-1, -1,  1),
            glm::vec3( 1,  1, -1), glm::vec3(-1,  1, -1), glm::vec3( 1, -1, -1), glm::vec3(-1, -1, -1)
        };

        int hash(int i, int j, int k) {
            return perm[perm[perm[i & 255] + (j & 255)] + (k & 255)];
        }

        float fade(float t) {
            return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
        }

        float lerp(float a, float b, float w){
            return a+(b-a)*w;
        }

    public:
        PerlinNoise3D(){
            for(int i=0; i<256; i++) perm.push_back(i);
            std::random_device rd;
            std::mt19937 gen(rd());
            std::shuffle(perm.begin(), perm.end(), gen);
            for(int i=0; i<256; i++) perm.push_back(perm[i]);
        }

        float evaluate(float x, float y, float z){
            //Calculate the cell lattice points i,j,k
            float fx = std::floorf(x), fy = std::floorf(y), fz = std::floorf(z);
            int i = (int)fx;
            int j = (int)fy;
            int k = (int)fz;
            glm::vec3 uvt = glm::vec3(x-fx,y-fy,z-fz);

            //Find the random vectors for all corners of the unit cell
            glm::vec3 g000 = g[hash(i, j, k) % 26];
            glm::vec3 g100 = g[hash(i + 1, j, k) % 26];
            glm::vec3 g010 = g[hash(i, j + 1, k) % 26];
            glm::vec3 g001 = g[hash(i, j, k + 1) % 26];
            glm::vec3 g110 = g[hash(i + 1, j + 1, k) % 26];
            glm::vec3 g011 = g[hash(i, j + 1, k + 1) % 26];
            glm::vec3 g101 = g[hash(i + 1, j, k + 1) % 26];
            glm::vec3 g111 = g[hash(i + 1, j + 1, k + 1) % 26];

            //Find the corresponding weighted heights wrt each corner
            float s000 = glm::dot(g000,uvt);
            float s100 = glm::dot(g100,uvt - glm::vec3(1.0f,0.0f,0.0f));
            float s010 = glm::dot(g010,uvt - glm::vec3(0.0f,1.0f,0.0f));
            float s001 = glm::dot(g001,uvt - glm::vec3(0.0f,0.0f,1.0f));
            float s110 = glm::dot(g110,uvt - glm::vec3(1.0f,1.0f,0.0f));
            float s011 = glm::dot(g011,uvt - glm::vec3(0.0f,1.0f,1.0f));
            float s101 = glm::dot(g101,uvt - glm::vec3(1.0f,0.0f,1.0f));
            float s111 = glm::dot(g111,uvt - glm::vec3(1.0f,1.0f,1.0f));

            //Smooth out the u,v,t values
            float uSmooth = fade(uvt.x);
            float vSmooth = fade(uvt.y);
            float tSmooth = fade(uvt.z);

            //Trilinear Interpolation to combine the values
            float bottomLeft = lerp(s000, s100, uSmooth);
            float bottomRight = lerp(s010, s110, uSmooth);
            float topLeft = lerp(s001, s101, uSmooth);
            float topRight = lerp(s011, s111, uSmooth);
            float bottom = lerp(bottomLeft,bottomRight,vSmooth);
            float top = lerp(topLeft,topRight,vSmooth);
            float result = lerp(bottom,top,tSmooth);

            return result;
        }
};

#endif