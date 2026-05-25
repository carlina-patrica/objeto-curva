#include<iostream>
#include<glad/glad.h>
#include<GLFW/glfw3.h>
#include<glm/glm.hpp>
#include<glm/gtc/matrix_transform.hpp>
#include<glm/gtc/type_ptr.hpp>

#include"shaderClass.h"
#include"VAO.h"
#include"VBO.h"
#include"EBO.h"

// Vértices de una pirámide (X, Y, Z + R, G, B)
GLfloat vertices[] = {
    // Coordenadas          /    Colores
    -0.5f, 0.0f,  0.5f,     0.969f, 0.925f, 0.157f, // Base frente-izq
     0.5f, 0.0f,  0.5f,     0.969f, 0.925f, 0.157f, // Base frente-der
     0.0f, 0.0f, -0.5f,     0.969f, 0.722f, 0.157f, // Base atrás
     0.0f, 0.8f,  0.0f,     0.969f, 0.824f, 0.157f  // Punta
};

// Índices para formar los triángulos de las caras
GLuint indices[] = {
    0, 1, 2, // Base
    0, 1, 3, // Cara frontal
    1, 2, 3, // Cara derecha
    2, 0, 3  // Cara izquierda
};

int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800, 800, "Piramide 3D Giratoria", NULL, NULL);
    if (window == NULL) {
        std::cout << "Fallo al crear la ventana" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    gladLoadGL();
    glViewport(0, 0, 800, 800);

    // ACTIVAR EL Z-BUFFER: Fundamental para que el 3D no se vea transparente
    glEnable(GL_DEPTH_TEST);

    Shader shaderProgram("default.vert", "default.frag");

    VAO VAO1;
    VAO1.Bind();
    VBO VBO1(vertices, sizeof(vertices));
    EBO EBO1(indices, sizeof(indices));

    // Enlace de atributos (0 = Posición, 1 = Color)
    VAO1.LinkAttrib(VBO1, 0, 3, GL_FLOAT, 6 * sizeof(float), (void*)0);
    VAO1.LinkAttrib(VBO1, 1, 3, GL_FLOAT, 6 * sizeof(float), (void*)(3 * sizeof(float)));

    VAO1.Unbind();
    VBO1.Unbind();
    EBO1.Unbind();

    // BUCLE DE RENDERIZADO
    while (!glfwWindowShouldClose(window)) {
        // Limpiamos tanto el color como el Depth Buffer (profundidad)
        glClearColor(0.490f, 0.910f, 0.894f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        shaderProgram.Activate();

        // --- LÓGICA DE LA CÁMARA ---
        float time = (float)glfwGetTime(); // Tiempo para animar
        float radius = 2.5f;               // Distancia de la cámara
        float camX = sin(time) * radius;   // Movimiento circular en X
        float camZ = cos(time) * radius;   // Movimiento circular en Z

        // Matriz de Vista: Donde está la cámara, a qué mira (0,0,0) y qué eje es "arriba" (Y)
        glm::mat4 view = glm::lookAt(glm::vec3(camX, 1.0f, camZ), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        // Matriz de Proyección: Perspectiva 3D
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), 1.0f, 0.1f, 100.0f);

        // Multiplicamos ambas para crear la matriz final de la cámara
        glm::mat4 camMatrix = projection * view;

        // Enviamos la matriz final al shader a través del Uniform
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram.ID, "camMatrix"), 1, GL_FALSE, glm::value_ptr(camMatrix));

        VAO1.Bind();
        // Dibujamos 12 índices (4 caras x 3 vértices)
        glDrawElements(GL_TRIANGLES, 12, GL_UNSIGNED_INT, 0);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Limpieza
    VAO1.Delete();
    VBO1.Delete();
    EBO1.Delete();
    shaderProgram.Delete();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}