#include "../header/Renderer.hpp"
#include "../header/save.hpp"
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
static int g_mouseX = 0;
static int g_mouseY = 0;  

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
// =========================================================================
// DESSIN POUR LA SÉLECTION (COLOR PICKING)
// -------------------------------------------------------------------------
// Cette fonction est appelée UNIQUEMENT quand l'utilisateur clique.
// Elle dessine toutes les arêtes avec des couleurs uniques (encodage de l'ID).
// Ensuite, on lit le pixel cliqué pour retrouver l'arête correspondante.
//
// PROTECTION AJOUTÉE : Si une arête a été supprimée, son pointeur "face"
// est nullptr. On doit l'ignorer pour éviter un crash.
// =========================================================================
static void dessinerPourSelection()
{
    // 1. Effacement de l'écran (fond noir pur)
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 2. Configuration des matrices (identique à display())
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0, 0, g_distance, 0, 0, 0, 0, 1, 0);

    glRotatef(g_rotX, 1, 0, 0);
    glRotatef(g_rotY, 0, 1, 0);
    glTranslatef(-g_cx, -g_cy, -g_cz);

    // 3. Désactivation de l'éclairage pour avoir des couleurs pures
    glDisable(GL_LIGHTING);
    glDisable(GL_DITHER);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glLineWidth(3.0f); // Ligne plus épaisse pour faciliter le clic

    // 4. Dessin des arêtes en couleurs uniques
    glBegin(GL_LINES);
    for (size_t i = 0; i < g_halfEdges->size(); ++i) {
        HalfEdge* he = (*g_halfEdges)[i];

        // --- PROTECTION 2 : Ignorer les arêtes invalides ---
        // Si l'arête a été supprimée (removeFace), son champ "face" ou "next"
        // est nullptr. On doit l'ignorer.
        if (!he || !he->face || !he->next || !he->next->next) {
            continue;
        }

        // --- ENCODAGE DE L'ID DANS LA COULEUR ---
        // On utilise les 3 canaux RGB (8 bits chacun) pour stocker l'ID.
        // On ajoute +1 pour éviter que l'ID 0 soit noir (couleur du fond).
        int id = he->id + 1;

        unsigned char r = id & 0xFF;         // Bits 0-7
        unsigned char g = (id >> 8) & 0xFF;  // Bits 8-15
        unsigned char b = (id >> 16) & 0xFF; // Bits 16-23

        glColor3ub(r, g, b);

        // Récupération des extrémités de l'arête
        Vertex* v1 = he->next->next->target; // Origine
        Vertex* v2 = he->target;             // Destination

        // Sécurité supplémentaire
        if (!v1 || !v2) continue;

        glVertex3f(v1->x, v1->y, v1->z);
        glVertex3f(v2->x, v2->y, v2->z);
    }
    glEnd();

    // 5. Restauration de l'état d'OpenGL
    glLineWidth(1.0f);
    glEnable(GL_DITHER);
    glEnable(GL_LIGHTING);

    // 6. Forcer le dessin (important pour que glReadPixels lise le bon pixel)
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
    if (idDecode >= 0) {
        for (size_t i = 0; i < g_halfEdges->size(); ++i) {
            HalfEdge* he = (*g_halfEdges)[i];
            // On ignore les arêtes invalides (supprimées)
            if (!he || !he->face || !he->next) continue;
            
            if (he->id == idDecode) {
                trouve = he;
                break;
            }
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
// =========================================================================
// DESSIN DU MAILLAGE (RENDU NORMAL)
// -------------------------------------------------------------------------
// Cette fonction parcourt toutes les faces du maillage et dessine leurs
// triangles. Elle est appelée à chaque image par display().
// 
//  PROTECTION AJOUTÉE : Si une face a été supprimée (removeFace), son
// pointeur "he" est nullptr. On doit l'ignorer pour éviter un crash.
// =========================================================================
static void dessinerMaillage()
{
    glBegin(GL_TRIANGLES);

    // On parcourt toutes les faces du maillage
    for (size_t i = 0; i < g_faces->size(); ++i) {
        const Face* f = (*g_faces)[i];

        // --- PROTECTION 1 : Ignorer les faces invalides ---
        // Si la face est nulle, ou si elle n'a pas de demi-arête de référence,
        // ou si son cycle "next" est brisé, on passe à la suivante.
        if (!f || !f->he || !f->he->next || !f->he->next->next) {
            continue;
        }

        // Récupération des 3 demi-arêtes du triangle
        HalfEdge* h0 = f->he;
        HalfEdge* h1 = h0->next;
        HalfEdge* h2 = h1->next;

        // Récupération des 3 sommets :
        // L'origine de h0 est la destination de h2 (car le cycle est h0 -> h1 -> h2 -> h0)
        const Vertex* a = h2->target;
        const Vertex* b = h0->target;
        const Vertex* c = h1->target;

        // Sécurité supplémentaire : si un sommet est invalide, on passe
        if (!a || !b || !c) continue;

        // --- CALCUL DE LA NORMALE DU TRIANGLE ---
        // La normale est le produit vectoriel de (b-a) et (c-a), normalisé.
        // Elle sert à l'éclairage (pour savoir comment la lumière frappe la face).
        float ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z;
        float vx = c->x - a->x, vy = c->y - a->y, vz = c->z - a->z;
        float nx = uy * vz - uz * vy;
        float ny = uz * vx - ux * vz;
        float nz = ux * vy - uy * vx;

        // Normalisation du vecteur
        float longueur = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (longueur > 1e-8f) {
            nx /= longueur;
            ny /= longueur;
            nz /= longueur;
        }

        // Envoi des données à OpenGL
        glNormal3f(nx, ny, nz);
        glVertex3f(a->x, a->y, a->z);
        glVertex3f(b->x, b->y, b->z);
        glVertex3f(c->x, c->y, c->z);
    }

    glEnd();
}

// =========================================================================
// AFFICHAGE DU TEXTE 2D (HUD)
// =========================================================================
static void dessinerHUD(int w, int h)
{
    // 1. Sauvegarde de l'état actuel d'OpenGL
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, w, 0, h); // Coordonnées 2D : (0,0) en bas à gauche

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // 2. Désactivation de la profondeur et de l'éclairage pour le texte
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);

    // 3. Couleur du texte (rouge vif pour le test, tu pourras mettre noir après)
    glColor3f(1.0f, 0.0f, 0.0f);

    // 4. Création et affichage du texte
    std::string texte = "Souris : (" + std::to_string(g_mouseX) + ", " + std::to_string(g_mouseY) + ")";
    
    // Position : 10 pixels de la gauche, 30 pixels du bas
    glRasterPos2i(10, 30); 
    glutBitmapString(GLUT_BITMAP_HELVETICA_18, (const unsigned char*)texte.c_str());

    // 5. Restauration de l'état d'OpenGL
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

// =========================================================================
// BOUCLE D'AFFICHAGE PRINCIPALE
// =========================================================================
static void display()
{
    // 1. Effacement de l'écran (fond blanc)
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f); 
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 2. Configuration de la caméra
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0, 0, g_distance, 0, 0, 0, 0, 1, 0);

    // 3. Position de la lumière
    GLfloat lumiere[] = { 0.5f, 1.0f, 1.0f, 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, lumiere);

    // =====================================================================
    // ÉTAPE 1 : DESSIN DE LA GRILLE FIXE (SANS ROTATION)
    // =====================================================================
    glDisable(GL_LIGHTING); // Pas de lumière pour la grille
    glColor3f(0.8f, 0.8f, 0.8f); // Gris clair
    glLineWidth(1.0f);

    // Calcul de la taille de la grille en fonction du maillage
    float tailleGrille = g_rayon * 3.0f; 
    float pas = tailleGrille / 10.0f;
    float ySol = -g_rayon; // La grille est placée juste en dessous du maillage

    glBegin(GL_LINES);
    for (int i = -10; i <= 10; ++i) {
        // Lignes parallèles à l'axe Z
        glVertex3f((float)i * pas, ySol, -tailleGrille);
        glVertex3f((float)i * pas, ySol,  tailleGrille);
        // Lignes parallèles à l'axe X
        glVertex3f(-tailleGrille, ySol, (float)i * pas);
        glVertex3f( tailleGrille, ySol, (float)i * pas);
    }
    glEnd();

    // =====================================================================
    // ÉTAPE 2 : DESSIN DU REPÈRE FIXE (AXES X, Y, Z AVEC FLÈCHES)
    // =====================================================================
    glDisable(GL_LIGHTING);
    
    // Taille des flèches (proportionnelle au maillage)
    float tailleAxe = g_rayon * 0.3f; 
    float tailleTete = tailleAxe * 0.1f; 
    float epaisseur = 1.5f; // Lignes très fines

    glLineWidth(epaisseur);

    // --- AXE X (ROUGE) ---
    glColor3f(1.0f, 0.0f, 0.0f);
    glBegin(GL_LINES);
    glVertex3f(0, 0, 0); glVertex3f(tailleAxe, 0, 0); // Corps
    glEnd();
    glBegin(GL_TRIANGLES); // Tête de flèche (2 triangles croisés)
    glVertex3f(tailleAxe, 0, 0); 
    glVertex3f(tailleAxe - tailleTete, tailleTete, 0);
    glVertex3f(tailleAxe - tailleTete, -tailleTete, 0);
    glVertex3f(tailleAxe, 0, 0); 
    glVertex3f(tailleAxe - tailleTete, 0, tailleTete);
    glVertex3f(tailleAxe - tailleTete, 0, -tailleTete);
    glEnd();

    // --- AXE Y (VERT) ---
    glColor3f(0.0f, 1.0f, 0.0f);
    glBegin(GL_LINES);
    glVertex3f(0, 0, 0); glVertex3f(0, tailleAxe, 0);
    glEnd();
    glBegin(GL_TRIANGLES);
    glVertex3f(0, tailleAxe, 0); 
    glVertex3f(tailleTete, tailleAxe - tailleTete, 0);
    glVertex3f(-tailleTete, tailleAxe - tailleTete, 0);
    glVertex3f(0, tailleAxe, 0); 
    glVertex3f(0, tailleAxe - tailleTete, tailleTete);
    glVertex3f(0, tailleAxe - tailleTete, -tailleTete);
    glEnd();

    // --- AXE Z (BLEU) ---
    glColor3f(0.0f, 0.0f, 1.0f);
    glBegin(GL_LINES);
    glVertex3f(0, 0, 0); glVertex3f(0, 0, tailleAxe);
    glEnd();
    glBegin(GL_TRIANGLES);
    glVertex3f(0, 0, tailleAxe); 
    glVertex3f(tailleTete, 0, tailleAxe - tailleTete);
    glVertex3f(-tailleTete, 0, tailleAxe - tailleTete);
    glVertex3f(0, 0, tailleAxe); 
    glVertex3f(0, tailleTete, tailleAxe - tailleTete);
    glVertex3f(0, -tailleTete, tailleAxe - tailleTete);
    glEnd();

    // =====================================================================
    // ÉTAPE 3 : DESSIN DU MAILLAGE (AVEC ROTATIONS)
    // =====================================================================
    // Les rotations s'appliquent UNIQUEMENT au maillage, pas à la grille.
    glRotatef(g_rotX, 1, 0, 0);
    glRotatef(g_rotY, 0, 1, 0);
    glTranslatef(-g_cx, -g_cy, -g_cz);

    if (g_filaire) {
        glDisable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glColor3f(0.2f, 0.2f, 0.2f); // Lignes sombres sur fond blanc
    } else {
        glEnable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glColor3f(0.55f, 0.65f, 0.85f); // Bleu clair
        
        GLfloat ambiante[] = { 0.5f, 0.5f, 0.5f, 1.0f };
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambiante);
    }

    dessinerMaillage();

    // =====================================================================
    // ÉTAPE 4 : DESSIN DE L'ARÊTE SÉLECTIONNÉE (ROUGE)
    // =====================================================================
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

    // =====================================================================
    // ÉTAPE 5 : AFFICHAGE DU HUD (TEXTE 2D)
    // =====================================================================
    int w = glutGet(GLUT_WINDOW_WIDTH);
    int h = glutGet(GLUT_WINDOW_HEIGHT);
    dessinerHUD(w, h);

    // Échange des tampons (affiche le rendu à l'écran)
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

static void mouvementSouris(int x, int y)
{
    g_mouseX = x;
    g_mouseY = y;
    glutPostRedisplay(); // Demande à FreeGLUT de redessiner
}

// Appelée quand la souris bouge avec le bouton enfoncé
static void glissement(int x, int y)
{
    // Mise à jour des coordonnées de la souris
    g_mouseX = x;
    g_mouseY = y;

    if (!g_glisse) return;
    g_rotY += (x - g_dernierX) * 0.5f;
    g_rotX += (y - g_dernierY) * 0.5f;
    g_dernierX = x;
    g_dernierY = y;
    glutPostRedisplay();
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
            
            g_selectedHE = nullptr; 
            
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

        // 'D' : Suppression des 2 faces autour de l'arête sélectionnée
    if (touche == 'd' || touche == 'D') {
        if (g_selectedHE && g_mesh) {
            std::cout << "Suppression des faces autour de HE" << g_selectedHE->id << "..." << std::endl;
            
            RemoveFaceCommand* cmd = new RemoveFaceCommand(g_mesh, g_selectedHE);
            if (cmd->execute()) {
                std::cout << "Suppression reussie !" << std::endl;
                g_history->clear(); // On vide l'historique (comme pour le Split)
                g_selectedHE = nullptr;
            } else {
                std::cout << "Echec de la suppression." << std::endl;
                delete cmd;
            }
            glutPostRedisplay();
        }
    }
        // 'A' : Ajouter une face (test avec les 3 premiers sommets du maillage)
        // 'A' : Ajouter une face visible (test)
        // 'A' : Ajouter une face visible (traversante)
        // 'A' : Ajouter une face à partir de l'arête sélectionnée et du sommet 6
    if (touche == 'a' || touche == 'A') {
        if (g_selectedHE && g_mesh) {
            // 1. Les 2 sommets de l'arête sélectionnée
            Vertex* vA = g_selectedHE->next->next->target; // Origine
            Vertex* vB = g_selectedHE->target;             // Destination

            // 2. Le 3ème sommet : toujours vertices[6] (pour faire un triangle "traversant")
            Vertex* vC = g_mesh->vertices[6];

            // 3. Création de la face
            AddFaceCommand* cmd = new AddFaceCommand(g_mesh, vA, vB, vC);
            if (cmd->execute()) {
                std::cout << "Face ajoutee : (" 
                          << vA->id << ", " << vB->id << ", " << vC->id << ")" << std::endl;
            }
            delete cmd;
            g_selectedHE = nullptr;
            glutPostRedisplay();
        } else {
            std::cout << "Selectionne une arete d'abord !" << std::endl;
        }
    }
    
    // 'V' : Supprimer le sommet de l'arête sélectionnée
    if (touche == 'v' || touche == 'V') {
        if (g_selectedHE && g_mesh) {
            // On prend le sommet cible de l'arête
            Vertex* sommetASupprimer = g_selectedHE->target; 
            RemoveVertexCommand* cmd = new RemoveVertexCommand(g_mesh, sommetASupprimer);
            if (cmd->execute()) {
                std::cout << "Sommet supprime !" << std::endl;
                g_selectedHE = nullptr;
            }
            delete cmd;
            glutPostRedisplay();
        }
    }
    // Echap : quitter
    if (touche == 'E'||touche=='e') {
    if (g_mesh) {
        std::cout << "Sauvegarde automatique avant fermeture..." << std::endl;
        saveToPly(*g_mesh, "maillage_modifie.ply");
    }
    glutLeaveMainLoop();
}
    if (touche == 27) { // Échap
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
    glutPassiveMotionFunc(mouvementSouris); // <-- AJOUTE CETTE LIGNE
    // Affichage de l'aide dans la console
        std::cout << "\nCommandes : glisser (clic gauche) = tourner | molette = zoom | "
              << "W = filaire/plein | Clic = selectionner | F = flip | S = split | D = supprimer arête | "
              << "A = ajouter face | V = supprimer sommet | Echap = quitter" << std::endl;
    // Lancement de la boucle principale (bloquante)
    glutMainLoop();
}