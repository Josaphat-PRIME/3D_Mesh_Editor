#include "../header/Renderer.hpp"

#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include <iostream>

// =====================================================================
// Variables partagees par les fonctions de rappel (callbacks) de FreeGLUT.
// FreeGLUT n'envoie aucun parametre utilisateur a ces fonctions : on
// passe donc par des variables globales, privees a ce fichier ("static").
// =====================================================================
static const std::vector<Face*>* g_faces = nullptr;  // maillage a dessiner (lecture seule)

static float g_cx = 0, g_cy = 0, g_cz = 0;    // centre du maillage
static float g_rayon = 1.0f;                   // rayon de la sphere qui l'englobe
static float g_distance = 3.0f;                // distance camera -> centre

static float g_rotX = 20.0f, g_rotY = -30.0f;  // rotation actuelle (en degres)
static bool  g_glisse = false;                 // le bouton gauche est-il enfonce ?
static int   g_dernierX = 0, g_dernierY = 0;   // derniere position de la souris
static bool  g_filaire = false;                // false = plein, true = filaire

// =====================================================================
// Dessin du maillage : on PARCOURT LA STRUCTURE HALF-EDGE.
// Pour chaque Face, on suit f->he puis next pour retrouver ses 3 sommets.
// =====================================================================
static void dessinerMaillage()
{
    glBegin(GL_TRIANGLES);
    for (size_t i = 0; i < g_faces->size(); ++i) {
        const Face* f = (*g_faces)[i];

        HalfEdge* h0 = f->he;
        HalfEdge* h1 = h0->next;
        HalfEdge* h2 = h1->next;

        // h0 va de a vers b, h1 de b vers c, h2 de c vers a.
        // L'origine de h0 est donc l'arrivee de h2.
        const Vertex* a = h2->target;
        const Vertex* b = h0->target;
        const Vertex* c = h1->target;

        // Normale du triangle = produit vectoriel (b - a) x (c - a), normalisee.
        float ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z;
        float vx = c->x - a->x, vy = c->y - a->y, vz = c->z - a->z;
        float nx = uy * vz - uz * vy;
        float ny = uz * vx - ux * vz;
        float nz = ux * vy - uy * vx;
        float longueur = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (longueur > 1e-8f) { nx /= longueur; ny /= longueur; nz /= longueur; }

        glNormal3f(nx, ny, nz);
        glVertex3f(a->x, a->y, a->z);
        glVertex3f(b->x, b->y, b->z);
        glVertex3f(c->x, c->y, c->z);
    }
    glEnd();
}

// Appelee par FreeGLUT chaque fois que la fenetre doit etre redessinee.
static void display()
{
    glClearColor(0.1f, 0.12f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0, 0, g_distance,   // position de la camera
              0, 0, 0,            // point regarde
              0, 1, 0);           // direction "haut"

    // La lumiere est placee AVANT les rotations : elle reste fixe par
    // rapport a la camera, et c'est le maillage qui tourne dans sa lumiere.
    GLfloat lumiere[] = { 0.5f, 1.0f, 1.0f, 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, lumiere);

    // Ordre important : on recentre le maillage sur l'origine (translation),
    // PUIS on le fait tourner. Il tourne ainsi autour de son propre centre.
    // (OpenGL applique ces transformations de bas en haut au maillage.)
    glRotatef(g_rotX, 1, 0, 0);
    glRotatef(g_rotY, 0, 1, 0);
    glTranslatef(-g_cx, -g_cy, -g_cz);

    if (g_filaire) {
        glDisable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);   // ne dessine que les aretes
        glColor3f(0.9f, 0.9f, 0.9f);
    } else {
        glEnable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);   // triangles pleins
        glColor3f(0.55f, 0.65f, 0.85f);
    }

    dessinerMaillage();
    glutSwapBuffers();
}

// Appelee au demarrage et a chaque redimensionnement de la fenetre.
static void reshape(int w, int h)
{
    if (h == 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)w / h, g_rayon * 0.01, g_rayon * 100.0);
}

// Clic de souris : on memorise le debut d'un glissement.
static void souris(int bouton, int etat, int x, int y)
{
    if (bouton == GLUT_LEFT_BUTTON) {
        g_glisse = (etat == GLUT_DOWN);
        g_dernierX = x;
        g_dernierY = y;
    }
}

// Souris deplacee bouton enfonce : le deplacement devient une rotation.
static void glissement(int x, int y)
{
    if (!g_glisse) return;
    g_rotY += (x - g_dernierX) * 0.5f;
    g_rotX += (y - g_dernierY) * 0.5f;
    g_dernierX = x;
    g_dernierY = y;
    glutPostRedisplay();
}

// Molette : on rapproche ou on eloigne la camera.
static void molette(int, int direction, int, int)
{
    if (direction > 0) g_distance *= 0.9f;
    else               g_distance *= 1.1f;
    g_distance = std::max(0.2f * g_rayon, std::min(g_distance, 20.0f * g_rayon));
    glutPostRedisplay();
}

// Clavier : W bascule filaire/plein, Echap quitte.
static void clavier(unsigned char touche, int, int)
{
    if (touche == 'w' || touche == 'W') {
        g_filaire = !g_filaire;
        glutPostRedisplay();
    }
    if (touche == 27) {
        glutLeaveMainLoop();
    }
}

// =====================================================================
// Point d'entree du module.
// =====================================================================
void lancerAffichage(int argc, char** argv,
                     const std::vector<Face*>& faces,
                     const std::vector<Vertex*>& vertices)
{
    g_faces = &faces;

    // Boite englobante du maillage -> centre et rayon, pour cadrer la camera.
    if (!vertices.empty()) {
        float minX = vertices[0]->x, maxX = minX;
        float minY = vertices[0]->y, maxY = minY;
        float minZ = vertices[0]->z, maxZ = minZ;
        for (size_t i = 1; i < vertices.size(); ++i) {
            minX = std::min(minX, vertices[i]->x);  maxX = std::max(maxX, vertices[i]->x);
            minY = std::min(minY, vertices[i]->y);  maxY = std::max(maxY, vertices[i]->y);
            minZ = std::min(minZ, vertices[i]->z);  maxZ = std::max(maxZ, vertices[i]->z);
        }
        g_cx = 0.5f * (minX + maxX);
        g_cy = 0.5f * (minY + maxY);
        g_cz = 0.5f * (minZ + maxZ);
        float dx = maxX - minX, dy = maxY - minY, dz = maxZ - minZ;
        g_rayon = 0.5f * std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    if (g_rayon < 1e-6f) g_rayon = 1.0f;
    g_distance = 3.0f * g_rayon;

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(800, 600);
    glutCreateWindow("Editeur de maillage 3D");

    // Quand on ferme la fenetre, glutMainLoop() rend la main au programme
    // (au lieu de tout arreter) : main() peut alors liberer la memoire.
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);                      // glColor3f colore aussi le materiau
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);  // eclaire aussi l'arriere des faces
    GLfloat ambiante[] = { 0.35f, 0.35f, 0.35f, 1.0f };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambiante);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutMouseFunc(souris);
    glutMotionFunc(glissement);
    glutMouseWheelFunc(molette);
    glutKeyboardFunc(clavier);

    std::cout << "\nCommandes : glisser (clic gauche) = tourner | molette = zoom | "
              << "W = filaire/plein | Echap = quitter" << std::endl;

    glutMainLoop();
}
