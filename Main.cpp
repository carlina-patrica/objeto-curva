#include <iostream>
#include <vector>
#include <cmath>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// ----------------------------
// PUNTO
// ----------------------------
struct Point
{
    float x, y;
};

// ----------------------------
// CONTROL POINTS
// ----------------------------
Point controlPoints[4] =
{
    {-0.8f, -0.5f},
    {-0.4f,  0.8f},
    { 0.4f, -0.8f},
    { 0.8f,  0.5f}
};

// ----------------------------
// CAMARA CONTROL
// ----------------------------
float camT = 0.0f;
bool animate = false;   // ?? ahora inicia pausado

// ----------------------------
// BÉZIER
// ----------------------------
Point bezier(Point p0, Point p1, Point p2, Point p3, float t)
{
    float u = 1.0f - t;

    float b0 = u * u * u;
    float b1 = 3 * u * u * t;
    float b2 = 3 * u * t * t;
    float b3 = t * t * t;

    return {
        b0 * p0.x + b1 * p1.x + b2 * p2.x + b3 * p3.x,
        b0 * p0.y + b1 * p1.y + b2 * p2.y + b3 * p3.y
    };
}

// ----------------------------
// SHADERS
// ----------------------------
const char* vertexShaderSource =
"#version 330 core\n"
"layout(location=0) in vec3 aPos;\n"
"uniform mat4 model;\n"
"uniform mat4 view;\n"
"uniform mat4 projection;\n"
"void main()\n"
"{\n"
"   gl_Position = projection * view * model * vec4(aPos,1.0);\n"
"}\0";

const char* fragmentShaderSource =
"#version 330 core\n"
"out vec4 FragColor;\n"
"void main()\n"
"{\n"
"   FragColor = vec4(1.0,0.3,0.7,1.0);\n"
"}\0";

// ----------------------------
// KEY CALLBACK (TOGGLE SPACE)
// ----------------------------
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS)
    {
        animate = !animate; // ?? toggle ON/OFF
    }
}

// ----------------------------
// MAIN
// ----------------------------
int main()
{
    glfwInit();

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800, 800, "Bezier Camera Toggle", NULL, NULL);

    glfwMakeContextCurrent(window);
    gladLoadGL();

    glViewport(0, 0, 800, 800);

    glfwSetKeyCallback(window, key_callback);

    // ----------------------------
    // SHADERS
    // ----------------------------
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertexShaderSource, NULL);
    glCompileShader(vs);

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragmentShaderSource, NULL);
    glCompileShader(fs);

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLuint modelLoc = glGetUniformLocation(program, "model");
    GLuint viewLoc = glGetUniformLocation(program, "view");
    GLuint projLoc = glGetUniformLocation(program, "projection");

    // ----------------------------
    // BUFFERS
    // ----------------------------
    GLuint VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, 10000 * sizeof(float), NULL, GL_DYNAMIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glm::mat4 projection = glm::perspective(glm::radians(45.0f), 1.0f, 0.1f, 100.0f);

    // ----------------------------
    // LOOP
    // ----------------------------
    while (!glfwWindowShouldClose(window))
    {
        glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // ----------------------------
        // CURVE (visual)
        // ----------------------------
        std::vector<float> vertices;

        for (float t = 0; t <= 1.0f; t += 0.01f)
        {
            Point p = bezier(controlPoints[0], controlPoints[1], controlPoints[2], controlPoints[3], t);

            vertices.push_back(p.x);
            vertices.push_back(p.y);
            vertices.push_back(0.0f);
        }

        for (int i = 0;i < 4;i++)
        {
            vertices.push_back(controlPoints[i].x);
            vertices.push_back(controlPoints[i].y);
            vertices.push_back(0.0f);
        }

        // ----------------------------
        // CAMERA POSITION
        // ----------------------------
        Point camP = bezier(controlPoints[0], controlPoints[1], controlPoints[2], controlPoints[3], camT);

        float nextT = camT + 0.01f;
        if (nextT > 1.0f) nextT = 1.0f;

        Point camTargetP = bezier(controlPoints[0], controlPoints[1], controlPoints[2], controlPoints[3], nextT);

        glm::vec3 camPos(camP.x, camP.y, 2.0f);
        glm::vec3 camTarget(camTargetP.x, camTargetP.y, 0.0f);
        glm::vec3 up(0, 1, 0);

        glm::mat4 view = glm::lookAt(camPos, camTarget, up);
        glm::mat4 model = glm::mat4(1.0f);

        // ----------------------------
        // SEND BUFFER
        // ----------------------------
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());

        // ----------------------------
        // DRAW
        // ----------------------------
        glUseProgram(program);

        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(projLoc, 1, GL_FALSE, glm::value_ptr(projection));

        glBindVertexArray(VAO);

        glDrawArrays(GL_LINE_STRIP, 0, 101);

        glPointSize(10);
        glDrawArrays(GL_POINTS, 101, 4);

        // ----------------------------
        // UPDATE CAMERA ONLY IF PLAYING
        // ----------------------------
        if (animate)
        {
            camT += 0.0003f;

            if (camT > 1.0f)
                camT = 0.0f;
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO);
    glDeleteProgram(program);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}