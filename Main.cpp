#include <iostream>
#include <vector>
#include <fstream>
#include <sstream>
#include <string>
#include <cmath>

// GLAD debe incluirse antes que GLFW. Carga los punteros a las funciones de OpenGL.
#include <glad/glad.h>
#include <GLFW/glfw3.h>

// Librerías GLM para matemáticas de gráficos 3D (vectores y matrices)
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// STB_IMAGE para la carga de texturas (imágenes PNG/JPG)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// ======================================================
// ESTRUCTURA DE VÉRTICE (Para el modelo 3D)
// ======================================================
struct Vertex
{
    glm::vec3 position;  // Coordenadas espaciales (X, Y, Z)
    glm::vec2 texCoords; // Coordenadas de textura UV (U, V)
    glm::vec3 normal;    // Vectores normales (Para cálculos de iluminación)
};

// ======================================================
// ESTRUCTURA DE PUNTO 2D (Para la curva Bézier)
// ======================================================
struct Point
{
    float x, y;
};

// ======================================================
// VARIABLES GLOBALES DE CONTROL
// ======================================================
// Definición de los 4 puntos de control iniciales para la curva Bézier Cúbica
Point controlPoints[4] =
{
    {-40.0f, -20.0f}, // P0: Inicio
    {-20.0f,  40.0f}, // P1: Control 1
    { 20.0f, -40.0f}, // P2: Control 2
    { 40.0f,  20.0f}  // P3: Fin
};

int selectedPoint = -1;  // Almacena el índice del punto que se está arrastrando con el mouse (-1 = ninguno)
bool animateCat = false; // Bandera para activar/desactivar el movimiento del gato
float catT = 0.0f;       // Parámetro 't' de la curva para el gato (va de 0.0 a 1.0)

// Identificadores de OpenGL para los buffers de la curva y los puntos de control
GLuint curveVAO, curveVBO;

// ======================================================
// FUNCIÓN MATEMÁTICA DE BÉZIER CÚBICA
// ======================================================
// Calcula la posición exacta en la curva usando los polinomios de Bernstein
Point bezier(Point p0, Point p1, Point p2, Point p3, float t)
{
    float u = 1.0f - t;

    // Coeficientes polinomiales
    float b0 = u * u * u;         // (1-t)^3
    float b1 = 3 * u * u * t;     // 3*(1-t)^2 * t
    float b2 = 3 * u * t * t;     // 3*(1-t) * t^2
    float b3 = t * t * t;         // t^3

    Point p;
    p.x = b0 * p0.x + b1 * p1.x + b2 * p2.x + b3 * p3.x;
    p.y = b0 * p0.y + b1 * p1.y + b2 * p2.y + b3 * p3.y;

    return p;
}

// ======================================================
// CALLBACK DE TECLADO
// ======================================================
// Escucha cuando se presiona una tecla (La barra espaciadora reinicia la animación)
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS)
    {
        animateCat = true;
        catT = 0.0f; // Reinicia el recorrido al inicio de la curva
    }
}

// ======================================================
// CALLBACK DE RATÓN (MOUSE)
// ======================================================
// Detecta el clic inicial para seleccionar un punto de control si se pincha cerca de él
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS)
    {
        double xpos, ypos;
        glfwGetCursorPos(window, &xpos, &ypos);

        // Conversión de coordenadas de pantalla (0 a 800) al espacio ortho (-50 a 50)
        float x = ((float)xpos / 800.0f) * 100.0f - 50.0f;
        float y = 50.0f - ((float)ypos / 800.0f) * 100.0f;

        // Buscar si el clic se hizo dentro del radio de interacción (5 unidades) de algún punto
        for (int i = 0; i < 4; i++)
        {
            float dx = x - controlPoints[i].x;
            float dy = y - controlPoints[i].y;
            float dist = sqrt(dx * dx + dy * dy);

            if (dist < 5.0f)
            {
                selectedPoint = i; // Guarda el punto seleccionado para moverlo en el loop principal
                break;
            }
        }
    }

    // Al soltar el clic izquierdo, se deja de arrastrar el punto
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_RELEASE)
    {
        selectedPoint = -1;
    }
}

// ======================================================
// SHADERS DEL GATO (Código GLSL)
// ======================================================
// Vertex Shader: Procesa los vértices, aplica matrices y pasa datos al fragment shader
const char* vertexShaderSource = R"(
#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aTex;
layout(location = 2) in vec3 aNormal;

out vec2 TexCoords;
out vec3 Normal;
out vec3 FragPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    FragPos = vec3(model * vec4(aPos, 1.0));
    // Corrección de normales escaladas usando la matriz inversa traspuesta
    Normal = mat3(transpose(inverse(model))) * aNormal;
    TexCoords = aTex;

    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

// Fragment Shader: Calcula el color del pixel aplicando textura e iluminación Lambertiana (difusa)
const char* fragmentShaderSource = R"(
#version 330 core

out vec4 FragColor;

in vec2 TexCoords;
in vec3 Normal;
in vec3 FragPos;

uniform sampler2D texture1;

void main()
{
    // Iluminación básica direccional
    vec3 lightDir = normalize(vec3(0.2, 0.2, 1.0)); 
    vec3 norm = normalize(Normal);

    float ambient = 0.65; // Luz ambiental mínima para que no haya zonas negras completas
    float diff = max(dot(norm, lightDir), 0.0) * 0.45; // Componente difusa de la luz
    float lighting = ambient + diff;

    vec4 texColor = texture(texture1, TexCoords);
    
    FragColor = vec4(texColor.rgb * lighting, texColor.a);
}
)";

// ======================================================
// SHADERS DE LA CURVA BÉZIER
// ======================================================
// Un juego de shaders simplificado (sin texturas ni luces) exclusivo para pintar las líneas y puntos morados
const char* curveVertexShader = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 curveProjection;
void main()
{
    gl_Position = curveProjection * vec4(aPos, 1.0);
}
)";

const char* curveFragmentShader = R"(
#version 330 core
out vec4 FragColor;
uniform vec3 curveColor;
void main()
{
    FragColor = vec4(curveColor, 1.0); // Aplica color uniforme (ej. magenta)
}
)";

// ======================================================
// PARSER / CARGADOR DE ARCHIVOS .OBJ
// ======================================================
// Lee manualmente el archivo OBJ línea por línea y triangula los polígonos
bool cargarOBJ(const std::string& ruta, std::vector<Vertex>& vertices)
{
    std::ifstream file(ruta);
    if (!file.is_open())
    {
        std::cout << "ERROR OBJ: No se pudo abrir el archivo.\n";
        return false;
    }

    std::vector<glm::vec3> posiciones;
    std::vector<glm::vec2> uvs;
    std::vector<glm::vec3> normales;
    std::string line;

    while (getline(file, line))
    {
        std::stringstream ss(line);
        std::string tipo;
        ss >> tipo;

        if (tipo == "v") // Vértice geométrico
        {
            glm::vec3 pos;
            ss >> pos.x >> pos.y >> pos.z;
            posiciones.push_back(pos);
        }
        else if (tipo == "vt") // Coordenada de textura
        {
            glm::vec2 uv;
            ss >> uv.x >> uv.y;
            uv.y = 1.0f - uv.y; // Voltear el eje Y de la textura (OpenGL la lee invertida)
            uvs.push_back(uv);
        }
        else if (tipo == "vn") // Vector normal
        {
            glm::vec3 normal;
            ss >> normal.x >> normal.y >> normal.z;
            normales.push_back(normal);
        }
        else if (tipo == "f") // Cara (Polígono)
        {
            std::vector<std::string> faceVertices;
            std::string vertexData;

            while (ss >> vertexData)
            {
                faceVertices.push_back(vertexData);
            }

            // Algoritmo de triangulación en abanico (Fan Triangulation) para soportar caras de más de 3 lados
            for (size_t i = 1; i < faceVertices.size() - 1; i++)
            {
                std::string triangle[3] = { faceVertices[0], faceVertices[i], faceVertices[i + 1] };

                for (int j = 0; j < 3; j++)
                {
                    std::stringstream fs(triangle[j]);
                    std::string p, t, n;

                    // El formato del OBJ es: posición/textura/normal
                    getline(fs, p, '/');
                    getline(fs, t, '/');
                    getline(fs, n, '/');

                    Vertex vert;
                    int posIndex = std::stoi(p) - 1;
                    vert.position = posiciones[posIndex];

                    if (!t.empty())
                    {
                        int texIndex = std::stoi(t) - 1;
                        vert.texCoords = uvs[texIndex];
                    }
                    if (!n.empty())
                    {
                        int normalIndex = std::stoi(n) - 1;
                        vert.normal = normales[normalIndex];
                    }
                    vertices.push_back(vert);
                }
            }
        }
    }
    file.close();
    std::cout << "OBJ CARGADO EXITOSAMENTE\n";
    return true;
}

// ======================================================
// CARGADOR DE TEXTURA OpenGL
// ======================================================
GLuint cargarTextura(const char* ruta)
{
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    // Parámetros de repetición y filtrado bilineal de la imagen
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_set_flip_vertically_on_load(true); // Invierte los bytes verticalmente al cargar
    int width, height, channels;
    unsigned char* data = stbi_load(ruta, &width, &height, &channels, 0);

    if (data)
    {
        GLenum format = (channels == 3) ? GL_RGB : GL_RGBA;
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        std::cout << "TEXTURA CARGADA EXITOSAMENTE\n";
    }
    stbi_image_free(data);
    return texture;
}

// ======================================================
// FUNCIÓN PRINCIPAL (MAIN)
// ======================================================
int main()
{
    // Inicialización y configuración del contexto de ventana con GLFW
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800, 800, "GATO BEZIER", NULL, NULL);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSetKeyCallback(window, key_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);

    // Cargar los punteros de funciones OpenGL nativas del sistema operativo con GLAD
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        return -1;
    }

    glViewport(0, 0, 800, 800);

    // Activar Z-Buffer para manejo correcto de profundidad 3D
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);

    // Activar canal alfa (Transparencia) para elementos 2D
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // ======================================================
    // COMPILACIÓN Y ENLAZADO DE SHADERS (GATO)
    // ======================================================
    GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
    glCompileShader(vertexShader);

    GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
    glCompileShader(fragmentShader);

    GLuint shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);

    // ======================================================
    // COMPILACIÓN Y ENLAZADO DE SHADERS (CURVA)
    // ======================================================
    GLuint curveVS = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(curveVS, 1, &curveVertexShader, NULL);
    glCompileShader(curveVS);

    GLuint curveFS = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(curveFS, 1, &curveFragmentShader, NULL);
    glCompileShader(curveFS);

    GLuint curveProgram = glCreateProgram();
    glAttachShader(curveProgram, curveVS);
    glAttachShader(curveProgram, curveFS);
    glLinkProgram(curveProgram);

    // ======================================================
    // CARGAR ARCHIVOS EXTERNOS
    // ======================================================
    std::vector<Vertex> vertices;
    if (!cargarOBJ("12221_Cat_v1_l3.obj", vertices))
    {
        return -1;
    }
    GLuint texture = cargarTextura("Cat_diffuse.png");

    // ======================================================
    // CONFIGURACIÓN VAO Y VBO PARA EL MODELO DEL GATO
    // ======================================================
    GLuint VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

    // Atributo 0: Posición de vértices
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(0);
    // Atributo 1: Coordenadas de Textura UV
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoords));
    glEnableVertexAttribArray(1);
    // Atributo 2: Vectores Normales
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);

    // ======================================================
    // CONFIGURACIÓN VAO Y VBO DINÁMICO PARA LA CURVA Y PUNTOS
    // ======================================================
    glGenVertexArrays(1, &curveVAO);
    glGenBuffers(1, &curveVBO);

    glBindVertexArray(curveVAO);
    glBindBuffer(GL_ARRAY_BUFFER, curveVBO);
    // Reservamos espacio dinámico (GL_DYNAMIC_DRAW) ya que los puntos cambian al arrastrar el ratón
    glBufferData(GL_ARRAY_BUFFER, 1000 * sizeof(glm::vec3), NULL, GL_DYNAMIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
    glEnableVertexAttribArray(0);

    // Matriz de Proyección Ortográfica (Plano de coordenadas de -50 a 50 en X e Y)
    glm::mat4 curveProjection = glm::ortho(-50.0f, 50.0f, -50.0f, 50.0f, -150.0f, 150.0f);

    // ======================================================
    // LOOP PRINCIPAL DE RENDERIZADO
    // ======================================================
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents(); // Captura interrupciones físicas (teclado/ratón)

        // Si se está arrastrando un punto de control con el mouse, actualiza sus coordenadas
        if (selectedPoint != -1)
        {
            double xpos, ypos;
            glfwGetCursorPos(window, &xpos, &ypos);

            float x = ((float)xpos / 800.0f) * 100.0f - 50.0f;
            float y = 50.0f - ((float)ypos / 800.0f) * 100.0f;

            controlPoints[selectedPoint].x = x;
            controlPoints[selectedPoint].y = y;
        }

        // Color de fondo oscuro (Limpieza de buffers)
        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // --- 1. RECALCULAR Y GENERAR LOS VÉRTICES DE LA CURVA LINEAL ---
        std::vector<glm::vec3> curveVertices;
        // Evaluar la ecuación de Bézier en 100 segmentos equidistantes (de t=0.0 a t=1.0)
        for (float t = 0.0f; t <= 1.0f; t += 0.01f)
        {
            Point p = bezier(controlPoints[0], controlPoints[1], controlPoints[2], controlPoints[3], t);
            curveVertices.push_back(glm::vec3(p.x, p.y, 0.0f));
        }
        // Adjuntar las posiciones actuales de los 4 puntos de control al final del vector
        for (int i = 0; i < 4; i++)
        {
            curveVertices.push_back(glm::vec3(controlPoints[i].x, controlPoints[i].y, 0.0f));
        }

        // Subir los datos refrescados al buffer dinámico de la GPU
        glBindBuffer(GL_ARRAY_BUFFER, curveVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, curveVertices.size() * sizeof(glm::vec3), curveVertices.data());

        // --- 2. DIBUJAR LA CURVA Y LOS RECUADROS DE CONTROL ---
        glUseProgram(curveProgram);
        glUniformMatrix4fv(glGetUniformLocation(curveProgram, "curveProjection"), 1, GL_FALSE, glm::value_ptr(curveProjection));

        // Pintar la línea de la trayectoria (Color magenta/fucsia)
        glUniform3f(glGetUniformLocation(curveProgram, "curveColor"), 1.0f, 0.0f, 1.0f);
        glBindVertexArray(curveVAO);
        glDrawArrays(GL_LINE_STRIP, 0, 101); // Dibuja la línea uniendo los 101 puntos evaluados

        // Pintar los 4 puntos de control cuadrados grandes interactivos
        glPointSize(15.0f);
        glDrawArrays(GL_POINTS, 101, 4);

        // --- 3. EVALUAR LA ANIMACIÓN Y POSICIÓN DEL GATO ---
        Point catPos;
        if (animateCat)
        {
            catPos = bezier(controlPoints[0], controlPoints[1], controlPoints[2], controlPoints[3], catT);
            catT += 0.0003f; // Factor de velocidad de la animación (más pequeño = más lento y suave)

            if (catT >= 1.0f)
            {
                catT = 1.0f;
                animateCat = false; // Detener animación al llegar al extremo P3
            }
        }
        else
        {
            // Si no está animado, el gato se queda quieto esperando en el punto de inicio P0
            catPos = bezier(controlPoints[0], controlPoints[1], controlPoints[2], controlPoints[3], 0.0f);
        }

        // --- 4. CONFIGURAR LA MATRIZ DE MODELADO DEL GATO (TRANSFORMACIONES GEOMÉTRICAS) ---
        glUseProgram(shaderProgram);
        glDisable(GL_BLEND); // Desactivar mezcla para que el modelo 3D sea opaco y no se transparente

        glm::mat4 model = glm::mat4(1.0f); // Inicializar en matriz identidad

        // Operación A: Mover el gato al punto correspondiente sobre el recorrido Bézier
        model = glm::translate(model, glm::vec3(catPos.x, catPos.y, 0.0f));

        // Calcular ángulo tangente de orientación usando trigonometría (atan2) con el siguiente punto más cercano
        float angle = 0.0f;
        if (animateCat && catT < 1.0f)
        {
            Point nextPos = bezier(controlPoints[0], controlPoints[1], controlPoints[2], controlPoints[3], glm::min(catT + 0.001f, 1.0f));
            angle = atan2(nextPos.y - catPos.y, nextPos.x - catPos.x);
        }
        else
        {
            Point nextPos = bezier(controlPoints[0], controlPoints[1], controlPoints[2], controlPoints[3], 0.001f);
            angle = atan2(nextPos.y - catPos.y, nextPos.x - catPos.x);
        }

        // Operación B: Rotar sobre el eje Z el ángulo del camino + 180° para invertir el frente y que la cabeza guíe el trayecto
        model = glm::rotate(model, angle + glm::radians(180.0f), glm::vec3(0.0f, 0.0f, 1.0f));

        // Operación C: Rotar 90° en el eje Y para corregir la malla (Lomo hacia el techo, patas hacia el piso virtual)
        model = glm::rotate(model, glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        // Operación D: Rotar 90° en el eje X para acostar por completo el modelo y que no flote de pie verticalmente
        model = glm::rotate(model, glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));

        // Operación E: Escala general del gato (Multiplicador de tamaño)
        model = glm::scale(model, glm::vec3(0.3f));

        // Enviar matrices de transformación resultantes a los shaders correspondientes
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(curveProjection));

        // Al ser una visualización 2D/Ortho controlada por la matriz de modelado, la vista permanece libre/Identidad
        glm::mat4 identityView = glm::mat4(1.0f);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(identityView));

        // Activar y enlazar el mapa de textura difusa del felino
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(glGetUniformLocation(shaderProgram, "texture1"), 0);

        // --- 5. RENDERIZADO FINAL DEL OBJETO ---
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)vertices.size()); // Renderiza todos los triángulos del modelo del gato

        glEnable(GL_BLEND); // Reactivar mezcla alfa para el siguiente frame

        glfwSwapBuffers(window); // Intercambio de buffers de pantalla (Double Buffering)
    }

    // ======================================================
    // LIMPIEZA DE MEMORIA (DEALOCACIÓN)
    // ======================================================
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &curveVAO);
    glDeleteBuffers(1, &curveVBO);

    glfwTerminate(); // Cierra el contexto de la ventana de GLFW de forma segura
    return 0;
}