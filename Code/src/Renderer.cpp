#include "../header/Renderer.hpp"

#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include <iostream>

// =========================================================================
// VARIABLES GLOBALES PARTAGÉES
// =========================================================================
// FreeGLUT est une bibliothèque C. Ses fonctions de rappel (callbacks) 
// ne prennent pas de paramètres utilisateur (pas de "this" ou de contexte).
// Pour que nos fonctions comme display() ou clavier() aient accès aux données,
// on est obligé de passer par des variables globales. Le mot-clé "static" 
// restreint leur portée à ce fichier Renderer.cpp (encapsulation).
// =========================================================================

static const std::vector<Face*>* g_faces = nullptr;  
// Pointeur vers le vecteur de faces (pour le dessin). "const" car on ne modifie pas le maillage ici.

static const std::vector<HalfEdge*>* g_halfEdges = nullptr; 
// Pointeur vers le vecteur de demi-arêtes. Nécessaire pour le "Picking" (sélection à la souris).

static Mesh* g_mesh = nullptr; 
// Pointeur vers le maillage complet. Permet d'appeler les méthodes de la classe Mesh (ex: flipEdge).

// Variables de caméra
static float g_cx = 0, g_cy = 0, g_cz = 0;    // Centre géométrique du maillage (pour le recentrer à l'écran)
static float g_rayon = 1.0f;                   // Rayon de la sphère englobante (pour calculer le zoom)
static float g_distance = 3.0f;                // Distance entre la caméra et le centre du maillage

// Variables d'interaction
static float g_rotX = 20.0f, g_rotY = -30.0f;  // Angles de rotation actuels (en degrés)
static bool  g_glisse = false;                 // Vrai si le bouton gauche de la souris est enfoncé
static int   g_dernierX = 0, g_dernierY = 0;   // Dernière position connue de la souris (pour calculer le delta)
static bool  g_filaire = false;                // Mode d'affichage : false = plein (shaded), true = filaire (wireframe)
static HalfEdge* g_selectedHE = nullptr; 
static CommandHistory* g_history = nullptr;      

// =========================================================================
// FONCTION DE SÉLECTION (PICKING)
// =========================================================================
// Cette fonction est appelée lors d'un clic. Elle parcourt toutes les arêtes,
// projette leurs extrémités à l'écran (2D) et cherche celle dont le milieu 
// est le plus proche du clic de la souris.
// Calcule la distance entre un point (px, py, pz) et un segment [A, B] dans l'espace 3D
static float distancePointSegment(float px, float py, float pz, 
                                  const Vertex* a, const Vertex* b) {
    float abx = b->x - a->x, aby = b->y - a->y, abz = b->z - a->z;
    float apx = px - a->x, apy = py - a->y, apz = pz - a->z;
    float ab2 = abx*abx + aby*aby + abz*abz;
    
    if (ab2 < 1e-8f) { // A et B sont confondus
        return std::sqrt(apx*apx + apy*apy + apz*apz);
    }
    
    // Projection de AP sur AB (paramètre t)
    float t = (apx*abx + apy*aby + apz*abz) / ab2;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    
    // Point le plus proche sur le segment
    float cx = a->x + t * abx;
    float cy = a->y + t * aby;
    float cz = a->z + t * abz;
    
    float dx = px - cx, dy = py - cy, dz = pz - cz;
    return std::sqrt(dx*dx + dy*dy + dz*dz);
}

// Dessine uniquement les arêtes en couleurs uniques dans le framebuffer arrière
static void dessinerPourSelection()
{
    // On efface tout (couleur + profondeur)
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f); // Fond noir pur
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Configuration des matrices (identiques à display)
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0, 0, g_distance, 0, 0, 0, 0, 1, 0);
    
    glRotatef(g_rotX, 1, 0, 0);
    glRotatef(g_rotY, 0, 1, 0);
    glTranslatef(-g_cx, -g_cy, -g_cz);

    // Désactive l'éclairage et le brouillage pour avoir des couleurs pures
    glDisable(GL_LIGHTING);
    glDisable(GL_DITHER);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glLineWidth(3.0f); // Ligne plus épaisse pour faciliter le clic

    // Dessin des arêtes
    glBegin(GL_LINES);
    for (size_t i = 0; i < g_halfEdges->size(); ++i) {
        HalfEdge* he = (*g_halfEdges)[i];
          // --- AJOUT : On ignore les arêtes supprimées ---
         if (!he->face || !he->next || !he->next->next) continue;
        int id = he->id;
        // Codage RGB de l'id
        unsigned char r = (id + 1) & 0xFF;        // +1 pour éviter que l'id 0 soit noir
        unsigned char g = ((id + 1) >> 8) & 0xFF;
        unsigned char b = ((id + 1) >> 16) & 0xFF;
        glColor3ub(r, g, b);

        Vertex* v1 = he->next->next->target;
        Vertex* v2 = he->target;
        glVertex3f(v1->x, v1->y, v1->z);
        glVertex3f(v2->x, v2->y, v2->z);
    }
    glEnd();

    glLineWidth(1.0f);
    glEnable(GL_DITHER);
    glEnable(GL_LIGHTING);
    
    // On force le dessin dans le tampon arrière pour pouvoir lire
    glFlush(); 
}

// Trouve l'arête la plus proche du clic via un rayon 3D
static void trouverAreteProche(int mouseX, int mouseY, int w, int h)
{
    if (!g_halfEdges) return;

    // 1. On dessine la scène colorée
    dessinerPourSelection();
    
    // 2. On lit le pixel au coordonnées du clic
    // ATTENTION : glReadPixels lit depuis le bas, donc h - mouseY
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    unsigned char pixel[3];
    glReadPixels(mouseX, h - mouseY, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, pixel);

    int r = pixel[0];
    int g = pixel[1];
    int b = pixel[2];

    // 3. On décode l'id
    int idDecode = r + (g << 8) + (b << 16) - 1; // On enlève le +1 du codage

    std::cout << "Couleur lue : (" << r << ", " << g << ", " << b << ") -> id = " << idDecode << std::endl;

    // 4. On cherche l'arête correspondante
    HalfEdge* trouve = nullptr;
    if (idDecode >= 0 && idDecode < (int)g_halfEdges->size()) {
        // Comme nos ids sont 0, 1, 2, ... on peut accéder directement
        // Mais on va quand même vérifier que l'id correspond
        HalfEdge* he = (*g_halfEdges)[idDecode];
        if (he->id == idDecode) {
            trouve = he;
        }
    }

    if (trouve) {
        g_selectedHE = trouve;
        std::cout << "Arete selectionnee : HE" << g_selectedHE->id << std::endl;
    } else {
        g_selectedHE = nullptr;
        std::cout << "Aucune arete selectionnee." << std::endl;
    }
    
    // 5. On redessine l'écran normal
    glutPostRedisplay();
}

// =========================================================================
// DESSIN DU MAILLAGE
// =========================================================================
static void dessinerMaillage()
{
    // On dessine des triangles un par un
    glBegin(GL_TRIANGLES);
    for (size_t i = 0; i < g_faces->size(); ++i) {
        const Face* f = (*g_faces)[i];
        // --- AJOUT : On ignore les faces vides ---
        if (!f->he || !f->he->next || !f->he->next->next) continue;
        
        // On récupère les 3 demi-arêtes qui forment le triangle
        HalfEdge* h0 = f->he;
        HalfEdge* h1 = h0->next;
        HalfEdge* h2 = h1->next;

        // Grâce à la structure Half-Edge, on retrouve les 3 sommets :
        // L'origine de h0 est l'arrivée de h2, etc.
        const Vertex* a = h2->target;
        const Vertex* b = h0->target;
        const Vertex* c = h1->target;

        // Calcul de la normale du triangle (pour l'éclairage).
        // C'est le produit vectoriel (b-a) x (c-a), normalisé.
        float ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z;
        float vx = c->x - a->x, vy = c->y - a->y, vz = c->z - a->z;
        float nx = uy * vz - uz * vy;
        float ny = uz * vx - ux * vz;
        float nz = ux * vy - uy * vx;
        float longueur = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (longueur > 1e-8f) { nx /= longueur; ny /= longueur; nz /= longueur; }

        // Envoi des données à OpenGL
        glNormal3f(nx, ny, nz);
        glVertex3f(a->x, a->y, a->z);
        glVertex3f(b->x, b->y, b->z);
        glVertex3f(c->x, c->y, c->z);
    }
    glEnd();
}

// =========================================================================
// BOUCLE D'AFFICHAGE PRINCIPALE
// =========================================================================
static void display()
{
    glClearColor(0.1f, 0.12f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0, 0, g_distance, 0, 0, 0, 0, 1, 0);

    GLfloat lumiere[] = { 0.5f, 1.0f, 1.0f, 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, lumiere);

    glRotatef(g_rotX, 1, 0, 0);
    glRotatef(g_rotY, 0, 1, 0);
    glTranslatef(-g_cx, -g_cy, -g_cz);

    if (g_filaire) {
        glDisable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glColor3f(0.9f, 0.9f, 0.9f);
    } else {
        glEnable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glColor3f(0.55f, 0.65f, 0.85f);
    }

    dessinerMaillage();

    if (g_selectedHE) {
        glDisable(GL_LIGHTING);
        glColor3f(1.0f, 0.0f, 0.0f);
        glLineWidth(3.0f);
        glBegin(GL_LINES);
        Vertex* v1 = g_selectedHE->next->next->target;
        Vertex* v2 = g_selectedHE->target;
        glVertex3f(v1->x, v1->y, v1->z);
        glVertex3f(v2->x, v2->y, v2->z);
        glEnd();
        glLineWidth(1.0f);
    }

    glutSwapBuffers();
}
// =========================================================================
// GESTION DU REDIMENSIONNEMENT DE LA FENÊTRE
// =========================================================================
static void reshape(int w, int h)
{
    if (h == 0) h = 1; // Évite une division par zéro
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    // Ajuste la perspective en fonction du ratio de la fenêtre
    gluPerspective(45.0, (double)w / h, g_rayon * 0.01, g_rayon * 100.0);
}

// =========================================================================
// GESTION DES ÉVÉNEMENTS SOURIS
// =========================================================================
static void souris(int bouton, int etat, int x, int y)
{
    if (bouton == GLUT_LEFT_BUTTON) {
        if (etat == GLUT_DOWN) {
            g_glisse = true;
            g_dernierX = x;
            g_dernierY = y;
        } else if (etat == GLUT_UP) {
            if (std::abs(x - g_dernierX) < 5 && std::abs(y - g_dernierY) < 5) {
                int w = glutGet(GLUT_WINDOW_WIDTH);
                int h = glutGet(GLUT_WINDOW_HEIGHT);
                
                // Attention : ici, on a besoin des matrices AVANT d'être modifiées
                // par les transformations. Le display() réinitialise la matrice à chaque frame, 
                // donc c'est bon.
                
                trouverAreteProche(x, y, w, h);
            }
            g_glisse = false;
        }
    }
}
// Appelée quand la souris bouge avec le bouton enfoncé
static void glissement(int x, int y)
{
    if (!g_glisse) return;
    // Plus la souris se déplace, plus on tourne le maillage
    g_rotY += (x - g_dernierX) * 0.5f;
    g_rotX += (y - g_dernierY) * 0.5f;
    g_dernierX = x;
    g_dernierY = y;
    glutPostRedisplay(); // Demande un redessin
}

// Appelée lors de l'utilisation de la molette de la souris
static void molette(int, int direction, int, int)
{
    if (direction > 0) g_distance *= 0.9f; // Rapproche la caméra
    else               g_distance *= 1.1f; // Éloigne la caméra
    
    // Limite la distance de zoom pour ne pas traverser le maillage ou s'éloigner à l'infini
    g_distance = std::max(0.2f * g_rayon, std::min(g_distance, 20.0f * g_rayon));
    glutPostRedisplay();
}

// =========================================================================
// GESTION DU CLAVIER
// =========================================================================
// Modifie la touche 'F' dans clavier() :
static void clavier(unsigned char touche, int, int)
{
    // 'W' : basculer filaire/plein
    if (touche == 'w' || touche == 'W') {
        g_filaire = !g_filaire;
        glutPostRedisplay();
    }
    
    // 'F' : Flip de l'arête sélectionnée
    if (touche == 'f' || touche == 'F') {
        if (g_selectedHE && g_mesh && g_history) {
            std::cout << "Flip sur HE" << g_selectedHE->id << "..." << std::endl;
            FlipCommand* cmd = new FlipCommand(g_mesh, g_selectedHE);
            g_history->executer(cmd);
            
            // >>> C'EST ICI : NE PAS METTRE g_selectedHE = nullptr; <<<
            
            glutPostRedisplay();
        }
    }
    
    // 'Z' : Undo
    if (touche == 'z' || touche == 'Z' || touche == 26) {
        if (g_history) {
            g_history->undo();
            g_selectedHE = nullptr;
            display(); // Force le redessin
        }
    }
    
    // 'Y' : Redo
    if (touche == 'y' || touche == 'Y' || touche == 25) {
        if (g_history) {
            g_history->redo();
            g_selectedHE = nullptr;
            display(); // Force le redessin
        }
    }

    // 'S' : Split de l'arête sélectionnée
    if (touche == 's' || touche == 'S') {
        if (g_selectedHE && g_mesh) {
            std::cout << "Split sur HE" << g_selectedHE->id << "..." << std::endl;
            
            // Création et exécution de la commande Split
            SplitCommand* cmd = new SplitCommand(g_mesh, g_selectedHE);
            if (cmd->execute()) {
                std::cout << "Split reussi !" << std::endl;
                g_selectedHE = nullptr; // Désélection après
            } else {
                std::cout << "Echec du split." << std::endl;
                delete cmd;
            }
            glutPostRedisplay();
        }
    }

    // Echap : quitter
    if (touche == 27) {
        glutLeaveMainLoop();
    }
}
// =========================================================================
// POINT D'ENTRÉE DU MODULE
// =========================================================================
void lancerAffichage(int argc, char** argv,
                     const std::vector<Face*>& faces,
                     const std::vector<Vertex*>& vertices,
                     const std::vector<HalfEdge*>& halfEdges,
                     Mesh* mesh,
                     CommandHistory* history)
{
    g_faces = &faces;
    g_halfEdges = &halfEdges;
    g_mesh = mesh;
    g_history = history; // AJOUT
         

    // Calcul de la boîte englobante du maillage.
    // Cela permet de trouver le centre (g_cx, g_cy, g_cz) et le rayon (g_rayon)
    // pour que la caméra soit bien positionnée dès le départ.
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
    if (g_rayon < 1e-6f) g_rayon = 1.0f; // Sécurité si le maillage est un point
    g_distance = 3.0f * g_rayon;         // Position initiale de la caméra

    // Initialisation de FreeGLUT
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(800, 600);
    glutCreateWindow("Editeur de maillage 3D");

    // Permet à glutMainLoop() de rendre la main quand on ferme la fenêtre
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);

    // Configuration OpenGL de base (profondeur, lumière, matériaux)
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE); // Éclaire l'intérieur du maillage aussi
    GLfloat ambiante[] = { 0.35f, 0.35f, 0.35f, 1.0f };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambiante);

    // Enregistrement des fonctions de rappel (callbacks)
    glutDisplayFunc(display);       // Quand il faut redessiner
    glutReshapeFunc(reshape);       // Quand la fenêtre change de taille
    glutMouseFunc(souris);          // Clics de souris
    glutMotionFunc(glissement);     // Mouvement de la souris (bouton enfoncé)
    glutMouseWheelFunc(molette);    // Molette de la souris
    glutKeyboardFunc(clavier);      // Appuis sur le clavier

    // Affichage de l'aide dans la console
    std::cout << "\nCommandes : glisser (clic gauche) = tourner | molette = zoom | "
              << "W = filaire/plein | Clic = selectionner | F = flip | Echap = quitter" << std::endl;

    // Lancement de la boucle principale (bloquante)
    glutMainLoop();
}