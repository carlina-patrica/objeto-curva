#ifndef VBO_CLASS_H
#define VBO_CLASS_H

#include <glad/glad.h>
#include <vector>

class VBO
{
public:
    GLuint ID;

    VBO(std::vector<float>& vertices);
    void Bind();
    void Unbind();
    void Delete();
};

#endif