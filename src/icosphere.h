#ifndef ICOSPHERE_H
#define ICOSPHERE_H
#include<vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include<map>

class IcoSphere{
    private:
        const float a = 0.525731f;   // 1 / sqrt(1 + PHI*PHI)
        const float b = 0.850651f;   // PHI * a
        std::map<std::pair<int,int>,int> hash;
        void Subdivide(){
            //Subdivide
            //Loop through each triangle
            std::pair<int,int> diff[] = {{0,1},{1,2},{0,2}};
            int index_order[3][3] = {{0,0,2},{1,1,0},{2,2,1}};
            std::vector<int> indices_copy;
            for(int i=0; i<indices.size(); i+=3){
                //Calculate and push midpoints
                //Find all three midpoints
                int M[3]={0};
                for(int l=0; l<3; l++){
                    auto [j,k] = diff[l];
                    int p = indices[i+j], q = indices[i+k];
                    std::pair<int,int> key = {std::min(p,q), std::max(p,q)};
                    if(hash.count(key)){
                        M[l] = hash[key];
                    }else{
                        M[l] = vertices.size()/2;   // vertex number, not slot
                        glm::vec3 midpoint = glm::normalize(vertices[2*p] + vertices[2*q]);
                        vertices.push_back(midpoint);
                        vertices.push_back(glm::vec3(0.0f));
                        hash[key] = M[l];
                    }
                }
                //Push the new triangles
                for(int l=0; l<3; l++){
                    indices_copy.push_back(indices[i+index_order[l][0]]);
                    indices_copy.push_back(M[index_order[l][1]]);
                    indices_copy.push_back(M[index_order[l][2]]);
                }
                indices_copy.push_back(M[0]);
                indices_copy.push_back(M[1]);
                indices_copy.push_back(M[2]);
            }

            indices = indices_copy;
        }

        void computeNormals(){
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

    public:
        int subdivisions=0;
        std::vector<glm::vec3> vertices = {
            {-a,  b,  0}, {0,0,0},   { a,  b,  0}, {0,0,0},   // 0, 1
            {-a, -b,  0}, {0,0,0},   { a, -b,  0}, {0,0,0},   // 2, 3
            { 0, -a,  b}, {0,0,0},   { 0,  a,  b}, {0,0,0},   // 4, 5
            { 0, -a, -b}, {0,0,0},   { 0,  a, -b}, {0,0,0},   // 6, 7
            { b,  0, -a}, {0,0,0},   { b,  0,  a}, {0,0,0},   // 8, 9
            {-b,  0, -a}, {0,0,0},   {-b,  0,  a}, {0,0,0}    // 10, 11
        };

        std::vector<int> indices = {
            0,11,5,   0,5,1,    0,1,7,    0,7,10,   0,10,11,
            1,5,9,    5,11,4,   11,10,2,  10,7,6,   7,1,8,
            3,9,4,    3,4,2,    3,2,6,    3,6,8,    3,8,9,
            4,9,5,    2,4,11,   6,2,10,   8,6,7,    9,8,1
        };
        IcoSphere(int subdivisions){
            this->subdivisions=subdivisions;
            for(int subdivide=0;subdivide<subdivisions;subdivide++){
                Subdivide();
            }
            computeNormals();
        }

        void data(std::vector<glm::vec3>& vertices,std::vector<int>& indices){
            vertices = this->vertices;
            indices = this->indices;
        }
};

#endif