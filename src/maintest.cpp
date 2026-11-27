#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdint>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "Mesh.hpp"

// =====================================================================
// 1. PARSING : lit un fichier .ply ASCII et remplit V et F
// =====================================================================
void parsePLY(const std::string& filename,
              std::vector<std::vector<float>>& V,
              std::vector<std::vector<int>>& F)
{
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cout << "Erreur : impossible d'ouvrir " << filename << std::endl;
        return;
    }

    std::string ligne;
    int nbVertex = 0;
    int nbFace = 0;

    while (std::getline(file, ligne)) {
        std::istringstream iss(ligne);
        std::string mot;
        iss >> mot;

        if (mot == "element") {
            std::string type;
            int n;
            iss >> type >> n;
            if (type == "vertex") nbVertex = n;
            else if (type == "face") nbFace = n;
        }
        if (ligne == "end_header") break;
    }

    V.reserve(nbVertex);
    F.reserve(nbFace);

    for (int i = 0; i < nbVertex; ++i) {
        std::getline(file, ligne);
        std::istringstream iss(ligne);
        float x, y, z;
        iss >> x >> y >> z;
        V.push_back({x, y, z});
    }

    for (int i = 0; i < nbFace; ++i) {
        std::getline(file, ligne);
        std::istringstream iss(ligne);
        int count;
        iss >> count;
        std::vector<int> face;
        face.reserve(count);
        for (int j = 0; j < count; ++j) {
            int idx;
            iss >> idx;
            face.push_back(idx);
        }
        F.push_back(face);
    }

    file.close();
    std::cout << "Parsing termine : " << V.size() << " sommets, "
              << F.size() << " faces." << std::endl;
}

// =====================================================================
// 2. CONSTRUCTION DES VERTEX
// =====================================================================
void construireVertex(const std::vector<std::vector<float>>& V,
                       std::vector<Vertex*>& tabVertex)
{
    tabVertex.resize(V.size());
    for (size_t i = 0; i < V.size(); ++i) {
        Vertex* temp = new Vertex;
        temp->x = V[i][0];
        temp->y = V[i][1];
        temp->z = V[i][2];
        temp->he = nullptr;
        temp->id = (int)i;
        tabVertex[i] = temp;
    }
}

// =====================================================================
// 3. CONSTRUCTION DES FACE
// =====================================================================
void construireFace(const std::vector<std::vector<int>>& F,
                     std::vector<Face*>& tabFace)
{
    tabFace.resize(F.size());
    for (size_t i = 0; i < F.size(); ++i) {
        Face* temp = new Face;
        temp->he = nullptr;
        tabFace[i] = temp;
    }
}

// =====================================================================
// 4. CONSTRUCTION DES HALFEDGE
// =====================================================================
void construireHalfEdges(const std::vector<std::vector<int>>& F,
                          std::vector<Vertex*>& tabVertex,
                          std::vector<Face*>& tabFace,
                          std::vector<HalfEdge*>& tabHE)
{
    tabHE.resize(3 * F.size());

    for (size_t i = 0; i < F.size(); ++i) {
        HalfEdge *HE0, *HE1, *HE2;
        HE0 = new HalfEdge;
        HE1 = new HalfEdge;
        HE2 = new HalfEdge;

        HE0->target = tabVertex[F[i][1]];
        HE1->target = tabVertex[F[i][2]];
        HE2->target = tabVertex[F[i][0]];

        HE0->next = HE1;
        HE1->next = HE2;
        HE2->next = HE0;

        HE0->twin = nullptr;
        HE1->twin = nullptr;
        HE2->twin = nullptr;

        HE0->face = tabFace[i];
        HE1->face = tabFace[i];
        HE2->face = tabFace[i];

        if (tabVertex[F[i][0]]->he == nullptr) tabVertex[F[i][0]]->he = HE0;
        if (tabVertex[F[i][1]]->he == nullptr) tabVertex[F[i][1]]->he = HE1;
        if (tabVertex[F[i][2]]->he == nullptr) tabVertex[F[i][2]]->he = HE2;

        tabFace[i]->he = HE0;

        HE0->id = (int)(3*i);
        HE1->id = (int)(3*i+1);
        HE2->id = (int)(3*i+2);

        tabHE[3*i]   = HE0;
        tabHE[3*i+1] = HE1;
        tabHE[3*i+2] = HE2;
    }

    std::cout << "Construction terminee : " << tabHE.size()
              << " half-edges crees." << std::endl;
}

// =====================================================================
// 5. RECHERCHE DES TWINS
// =====================================================================
struct EdgeKey {
    int a, b;
    HalfEdge* he;
};

void trouverTwins(std::vector<HalfEdge*>& tabHE)
{
    std::cout << "Recherche des twins en cours (tri de "
              << tabHE.size() << " aretes)..." << std::endl;

    std::vector<EdgeKey> keys;
    keys.resize(tabHE.size());

    for (size_t i = 0; i < tabHE.size(); ++i) {
        HalfEdge* he = tabHE[i];
        int origine = he->next->next->target->id;
        int cible   = he->target->id;
        keys[i].a = std::min(origine, cible);
        keys[i].b = std::max(origine, cible);
        keys[i].he = he;
    }

    std::sort(keys.begin(), keys.end(), [](const EdgeKey& k1, const EdgeKey& k2) {
        if (k1.a != k2.a) return k1.a < k2.a;
        return k1.b < k2.b;
    });

    size_t i = 0;
    while (i < keys.size()) {
        if (i + 1 < keys.size() &&
            keys[i].a == keys[i+1].a &&
            keys[i].b == keys[i+1].b) {
            keys[i].he->twin   = keys[i+1].he;
            keys[i+1].he->twin = keys[i].he;
            i += 2;
        } else {
            keys[i].he->twin = nullptr;
            i += 1;
        }
    }

    std::cout << "Recherche des twins terminee." << std::endl;
}

// =====================================================================
// 6. AFFICHAGE TEXTE DE LA STRUCTURE HALF-EDGE  (version O(N))
// =====================================================================
void afficherHalfEdges(const std::vector<HalfEdge*>& tabHE,
                       size_t maxLignes,
                       bool afficherTout)
{
    size_t limite = afficherTout ? tabHE.size() : std::min(maxLignes, tabHE.size());
    std::cout << "\n--- Recapitulatif (" << limite << " sur "
              << tabHE.size() << " half-edges) ---\n";

    for (size_t i = 0; i < limite; ++i) {
        HalfEdge* he = tabHE[i];
        int origine = he->next->next->target->id;
        int cible   = he->target->id;

        std::cout << "HE" << i << " (" << origine << " -> " << cible << ") : ";

        if (he->twin == nullptr) {
            std::cout << "pas de twin (bord)\n";
        } else {
            std::cout << "twin = HE" << he->twin->id << "\n";
        }
    }

    if (!afficherTout && tabHE.size() > maxLignes) {
        std::cout << "... (" << (tabHE.size() - maxLignes)
                  << " half-edges supplémentaires non affichés)\n";
    }
}

// =====================================================================
// 7. CONSTRUCTION DES BUFFERS OPENGL A PARTIR DES HALF-EDGES
// =====================================================================
void construireBuffersDepuisHalfEdges(const std::vector<Face*>& tabFace,
                                      std::vector<float>& positions,
                                      std::vector<float>& normals)
{
    positions.clear();
    normals.clear();
    positions.reserve(tabFace.size() * 9);
    normals.reserve(tabFace.size() * 9);

    for (Face* f : tabFace) {
        HalfEdge* h0 = f->he;
        HalfEdge* h1 = h0->next;
        HalfEdge* h2 = h1->next;

        Vertex* v0 = h2->target;   // origine de h0
        Vertex* v1 = h0->target;
        Vertex* v2 = h1->target;

        float ux = v1->x - v0->x, uy = v1->y - v0->y, uz = v1->z - v0->z;
        float wx = v2->x - v0->x, wy = v2->y - v0->y, wz = v2->z - v0->z;
        float nx = uy*wz - uz*wy;
        float ny = uz*wx - ux*wz;
        float nz = ux*wy - uy*wx;
        float len = std::sqrt(nx*nx + ny*ny + nz*nz);
        if (len > 1e-8f) { nx/=len; ny/=len; nz/=len; }

        positions.push_back(v0->x); positions.push_back(v0->y); positions.push_back(v0->z);
        positions.push_back(v1->x); positions.push_back(v1->y); positions.push_back(v1->z);
        positions.push_back(v2->x); positions.push_back(v2->y); positions.push_back(v2->z);

        normals.push_back(nx); normals.push_back(ny); normals.push_back(nz);
        normals.push_back(nx); normals.push_back(ny); normals.push_back(nz);
        normals.push_back(nx); normals.push_back(ny); normals.push_back(nz);
    }
}

// =====================================================================
// 8. CALLBACKS SOURIS POUR LA CAMERA
// =====================================================================
static float rotX = 0.0f, rotY = 0.0f, dist = 3.0f;
static float g_taille = 1.0f;                          // NOUVEAU : taille du maillage
static bool  dragging = false;
static double lastX = 0, lastY = 0;

static void mouseButton(GLFWwindow* w, int button, int action, int) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) { dragging = true; glfwGetCursorPos(w, &lastX, &lastY); }
        else if (action == GLFW_RELEASE) dragging = false;
    }
}
static void cursorPos(GLFWwindow*, double xpos, double ypos) {
    if (dragging) {
        rotY += float(xpos - lastX) * 0.3f;            // MODIFIE : 0.5 -> 0.3
        rotX += float(ypos - lastY) * 0.3f;            // MODIFIE : 0.5 -> 0.3
        if (rotX >  89.0f) rotX =  89.0f;
        if (rotX < -89.0f) rotX = -89.0f;
        lastX = xpos; lastY = ypos;
    }
}
static void scroll(GLFWwindow*, double, double yoff) {
    // MODIFIE : zoom proportionnel a la taille du maillage
    float pas  = g_taille * 0.05f;
    dist      -= float(yoff) * pas;
    float dmin = g_taille * 0.02f;
    float dmax = g_taille * 20.0f;
    if (dist < dmin) dist = dmin;
    if (dist > dmax) dist = dmax;
}

// =====================================================================
// 9. SHADERS
// =====================================================================
static const char* vsSrc = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uMVP;
uniform mat4 uModel;
out vec3 vNormal;
void main() {
    vNormal = mat3(uModel) * aNormal;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

static const char* fsSrc = R"(
#version 330 core
in vec3 vNormal;
out vec4 FragColor;
uniform vec3 uLightDir;
uniform vec3 uColor;
void main() {
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    float d = max(dot(N, L), 0.0);
    FragColor = vec4(uColor * (0.35 + 0.65*d), 1.0);
}
)";

// ===== Shaders simple pour points et lignes (sans eclairage) =====
static const char* simpleVs = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uMVP;
void main() {
    gl_Position = uMVP * vec4(aPos, 1.0);
    gl_PointSize = 4.0;
}
)";

static const char* simpleFs = R"(
#version 330 core
out vec4 FragColor;
uniform vec3 uColor;
void main() {
    FragColor = vec4(uColor, 1.0);
}
)";

static GLuint compile(GLenum t, const char* s) {
    GLuint sh = glCreateShader(t);
    glShaderSource(sh, 1, &s, nullptr);
    glCompileShader(sh);
    GLint ok; glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[2048]; glGetShaderInfoLog(sh, 2048, 0, log); std::cerr << log << "\n"; }
    return sh;
}
static GLuint makeProgram() {
    GLuint v = compile(GL_VERTEX_SHADER, vsSrc);
    GLuint f = compile(GL_FRAGMENT_SHADER, fsSrc);
    GLuint p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

// ===== Program pour points/lignes =====
static GLuint makeSimpleProgram() {
    GLuint v = compile(GL_VERTEX_SHADER, simpleVs);
    GLuint f = compile(GL_FRAGMENT_SHADER, simpleFs);
    GLuint p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

// =====================================================================
// MAIN
// =====================================================================
int main(int argc, char** argv) {
    const char* chemin = (argc > 1) ? argv[1] : "fan.ply";

    // --- Etape 1 : parsing PLY ---
    std::vector<std::vector<float>> V;
    std::vector<std::vector<int>>   F;
    parsePLY(chemin, V, F);
    if (V.empty() || F.empty()) {
        std::cerr << "Parsing vide ou echoue.\n";
        return -1;
    }

    // --- Etape 2 : construction de la structure half-edge ---
    std::vector<Vertex*>   tabVertex;
    std::vector<Face*>     tabFace;
    std::vector<HalfEdge*> tabHE;

    construireVertex(V, tabVertex);
    construireFace(F, tabFace);
    construireHalfEdges(F, tabVertex, tabFace, tabHE);
    trouverTwins(tabHE);

    // --- Etape 3 : affichage TEXTE (uniquement pour petits maillages) ---
    if (tabHE.size() <= 100000) {
        bool   afficherTout = false;
        size_t maxLignes    = 20;
        afficherHalfEdges(tabHE, maxLignes, afficherTout);
    } else {
        std::cout << "\n--- Recapitulatif : ignore ("
                  << tabHE.size() << " half-edges, trop volumineux) ---\n";
    }

    // --- Etape 4 : buffer OpenGL a partir des half-edges ---
    std::cout << "\nConstruction des buffers OpenGL depuis les half-edges...\n";
    std::vector<float> positions, normals;
    construireBuffersDepuisHalfEdges(tabFace, positions, normals);
    std::cout << "Buffers OK : " << positions.size()/3 << " sommets.\n";

    // --- Etape 5 : calcul des bornes pour la camera ---
    float minX=1e30f,maxX=-1e30f,minY=1e30f,maxY=-1e30f,minZ=1e30f,maxZ=-1e30f;
    for (size_t i = 0; i < tabVertex.size(); ++i) {
        minX = std::min(minX, tabVertex[i]->x); maxX = std::max(maxX, tabVertex[i]->x);
        minY = std::min(minY, tabVertex[i]->y); maxY = std::max(maxY, tabVertex[i]->y);
        minZ = std::min(minZ, tabVertex[i]->z); maxZ = std::max(maxZ, tabVertex[i]->z);
    }
    float cx = (minX+maxX)*0.5f, cy = (minY+maxY)*0.5f, cz = (minZ+maxZ)*0.5f;
    float taille = std::max({maxX-minX, maxY-minY, maxZ-minZ});
    std::cout << "Centre : (" << cx << ", " << cy << ", " << cz << ")\n";
    std::cout << "Taille : " << taille << "\n";
    if (taille < 1e-6f) {
        std::cerr << "ATTENTION : maillage de taille nulle.\n";
        taille = 1.0f;
    }
    g_taille = taille;                                 // NOUVEAU : pour la molette
    dist     = taille * 0.6f;                          // MODIFIE : 2.0 -> 0.6

    // --- Etape 6 : init GLFW / GLEW / shaders / buffers GPU ---
    if (!glfwInit()) { std::cerr << "GLFW init KO\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* win = glfwCreateWindow(1000, 800, "Viewer PLY (half-edge)", nullptr, nullptr);
    if (!win) { std::cerr << "Fenetre KO\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(win);
    glfwSetMouseButtonCallback(win, mouseButton);
    glfwSetCursorPosCallback(win, cursorPos);
    glfwSetScrollCallback(win, scroll);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) { std::cerr << "GLEW KO\n"; return -1; }
    glEnable(GL_DEPTH_TEST);

    std::cout << "OpenGL   : " << glGetString(GL_VERSION)  << "\n";
    std::cout << "Renderer : " << glGetString(GL_RENDERER) << "\n";

    GLuint program = makeProgram();
    glUseProgram(program);

    // ===== Buffers pour les FACES =====
    GLuint vao, vboPos, vboNorm;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    glGenBuffers(1, &vboPos);
    glBindBuffer(GL_ARRAY_BUFFER, vboPos);
    glBufferData(GL_ARRAY_BUFFER, positions.size()*sizeof(float),
                 positions.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3*sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glGenBuffers(1, &vboNorm);
    glBindBuffer(GL_ARRAY_BUFFER, vboNorm);
    glBufferData(GL_ARRAY_BUFFER, normals.size()*sizeof(float),
                 normals.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 3*sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);

    GLsizei nbSommets = (GLsizei)(positions.size() / 3);
    std::cout << "Nb sommets envoyes au GPU : " << nbSommets
              << " (soit " << (nbSommets / 3) << " triangles)\n";

    // ========== BUFFER DES SOMMETS (POINTS) ==========
    std::vector<float> pointsBuffer;
    pointsBuffer.reserve(tabVertex.size() * 3);
    for (Vertex* v : tabVertex) {
        pointsBuffer.push_back(v->x);
        pointsBuffer.push_back(v->y);
        pointsBuffer.push_back(v->z);
    }

    GLuint vaoPts, vboPts;
    glGenVertexArrays(1, &vaoPts);
    glBindVertexArray(vaoPts);
    glGenBuffers(1, &vboPts);
    glBindBuffer(GL_ARRAY_BUFFER, vboPts);
    glBufferData(GL_ARRAY_BUFFER, pointsBuffer.size()*sizeof(float),
                 pointsBuffer.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3*sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    GLsizei nbPoints = (GLsizei)tabVertex.size();

    // ========== BUFFER DES HALF-EDGES (LIGNES) ==========
    std::vector<float> linesBuffer;
    linesBuffer.reserve(tabHE.size() * 6);
    for (HalfEdge* he : tabHE) {
        Vertex* origine = he->next->next->target;
        Vertex* cible   = he->target;
        linesBuffer.push_back(origine->x);
        linesBuffer.push_back(origine->y);
        linesBuffer.push_back(origine->z);
        linesBuffer.push_back(cible->x);
        linesBuffer.push_back(cible->y);
        linesBuffer.push_back(cible->z);
    }

    GLuint vaoLines, vboLines;
    glGenVertexArrays(1, &vaoLines);
    glBindVertexArray(vaoLines);
    glGenBuffers(1, &vboLines);
    glBindBuffer(GL_ARRAY_BUFFER, vboLines);
    glBufferData(GL_ARRAY_BUFFER, linesBuffer.size()*sizeof(float),
                 linesBuffer.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3*sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    GLsizei nbLineVerts = (GLsizei)(linesBuffer.size() / 3);

    GLuint simpleProg = makeSimpleProgram();
    GLint simpleLocMVP   = glGetUniformLocation(simpleProg, "uMVP");
    GLint simpleLocColor = glGetUniformLocation(simpleProg, "uColor");

    std::cout << "Points    : " << nbPoints    << "\n";
    std::cout << "Segments  : " << (nbLineVerts / 2) << "\n";

    // On peut liberer les buffers CPU, tout est sur le GPU
    positions.clear(); positions.shrink_to_fit();
    normals.clear();   normals.shrink_to_fit();
    pointsBuffer.clear(); pointsBuffer.shrink_to_fit();
    linesBuffer.clear();  linesBuffer.shrink_to_fit();

    GLint locMVP   = glGetUniformLocation(program, "uMVP");
    GLint locModel = glGetUniformLocation(program, "uModel");
    GLint locLight = glGetUniformLocation(program, "uLightDir");
    GLint locColor = glGetUniformLocation(program, "uColor");

    // --- Etape 7 : boucle de rendu ---
    while (!glfwWindowShouldClose(win)) {
        int w, h;
        glfwGetFramebufferSize(win, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.1f, 0.12f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float cx_ = std::cos(rotX*3.14159265f/180), sx_ = std::sin(rotX*3.14159265f/180);
        float cy_ = std::cos(rotY*3.14159265f/180), sy_ = std::sin(rotY*3.14159265f/180);

        float model[16] = {
             cy_,      0,    -sy_,    0,
            -sx_*sy_,  cx_, -sx_*cy_, 0,
             cx_*sy_,  sx_,  cx_*cy_, 0,
             0,        0,    0,       1
        };
        float view[16] = {
            1,0,0,0,
            0,1,0,0,
            0,0,1,0,
            -cx, -cy, -cz - dist, 1
        };
        float aspect = (h>0) ? float(w)/float(h) : 1.0f;
        float fov = 45.0f * 3.14159265f / 180.0f;
        float f = 1.0f / std::tan(fov*0.5f);
        float znear = taille * 0.001f, zfar = taille * 10.0f;
        float proj[16] = {
            f/aspect, 0, 0, 0,
            0, f, 0, 0,
            0, 0, (zfar+znear)/(znear-zfar), -1,
            0, 0, (2*zfar*znear)/(znear-zfar), 0
        };
        auto mul = [](const float* A, const float* B, float* R){
            for (int i=0;i<4;++i) for (int j=0;j<4;++j) {
                float s=0; for (int k=0;k<4;++k) s += A[k*4+j]*B[i*4+k];
                R[i*4+j]=s;
            }
        };
        float tmp[16], mvp[16];
        mul(view, model, tmp);
        mul(proj, tmp, mvp);

        // 1) Les faces
        glUseProgram(program);
        glUniformMatrix4fv(locMVP,   1, GL_FALSE, mvp);
        glUniformMatrix4fv(locModel, 1, GL_FALSE, model);
        glUniform3f(locLight, 0.4f, 0.8f, 0.6f);
        glUniform3f(locColor, 0.35f, 0.40f, 0.45f);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, nbSommets);
        glBindVertexArray(0);

        // 2) Les half-edges
        if (tabHE.size() < 500000) {
            glUseProgram(simpleProg);
            glUniformMatrix4fv(simpleLocMVP, 1, GL_FALSE, mvp);
            glUniform3f(simpleLocColor, 1.0f, 0.4f, 0.0f);
            glLineWidth(1.0f);
            glBindVertexArray(vaoLines);
            glDrawArrays(GL_LINES, 0, nbLineVerts);
            glBindVertexArray(0);
        }

        // 3) Les sommets
        if (tabVertex.size() < 500000) {
            glUseProgram(simpleProg);
            glUniformMatrix4fv(simpleLocMVP, 1, GL_FALSE, mvp);
            glUniform3f(simpleLocColor, 0.2f, 1.0f, 0.3f);
            glPointSize(4.0f);
            glBindVertexArray(vaoPts);
            glDrawArrays(GL_POINTS, 0, nbPoints);
            glBindVertexArray(0);
        }

        glfwSwapBuffers(win);
        glfwPollEvents();
    }

    // --- Nettoyage ---
    glDeleteBuffers(1, &vboPos);
    glDeleteBuffers(1, &vboNorm);
    glDeleteBuffers(1, &vboPts);
    glDeleteBuffers(1, &vboLines);
    glDeleteVertexArrays(1, &vao);
    glDeleteVertexArrays(1, &vaoPts);
    glDeleteVertexArrays(1, &vaoLines);
    glDeleteProgram(program);
    glDeleteProgram(simpleProg);
    glfwDestroyWindow(win);
    glfwTerminate();

    for (auto* v : tabVertex) delete v;
    for (auto* f : tabFace)   delete f;
    for (auto* h : tabHE)     delete h;

    return 0;
}