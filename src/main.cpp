#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>

#include "Mesh.hpp"

// =====================================================================
// 1. PARSING : lit un fichier .ply ASCII et remplit V (positions brutes)
//    et F (triangles bruts, sous forme d'indices de sommets).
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

    // --- lecture du header, jusqu'a end_header ---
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

        if (ligne == "end_header") {
            break;
        }
    }

    // --- lecture des sommets ---
    for (int i = 0; i < nbVertex; ++i) {
        std::getline(file, ligne);
        std::istringstream iss(ligne);
        float x, y, z;
        iss >> x >> y >> z;
        V.push_back({x, y, z});
    }

    // --- lecture des faces ---
    for (int i = 0; i < nbFace; ++i) {
        std::getline(file, ligne);
        std::istringstream iss(ligne);
        int count;
        iss >> count;
        std::vector<int> face;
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
// 2. CONSTRUCTION DES VERTEX : transforme V (positions brutes) en
//    vrais objets Vertex*, avec leur id et he initialise a nullptr.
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
// 3. CONSTRUCTION DES FACE : transforme F en vrais objets Face*.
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
// 4. CONSTRUCTION DES HALFEDGE : pour chaque triangle, cree ses 3
//    demi-aretes (target, next, face), et relie Vertex::he / Face::he.
//    Le twin reste a nullptr ici ; il est rempli par trouverTwins().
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

        // target : chaque demi-arete pointe vers le sommet SUIVANT
        HE0->target = tabVertex[F[i][1]];
        HE1->target = tabVertex[F[i][2]];
        HE2->target = tabVertex[F[i][0]];

        // next : les 3 demi-aretes bouclent autour du triangle
        HE0->next = HE1;
        HE1->next = HE2;
        HE2->next = HE0;

        // twin : inconnu pour l'instant, rempli plus tard par trouverTwins()
        HE0->twin = nullptr;
        HE1->twin = nullptr;
        HE2->twin = nullptr;

        // face : les 3 demi-aretes appartiennent au meme triangle
        HE0->face = tabFace[i];
        HE1->face = tabFace[i];
        HE2->face = tabFace[i];

        // Vertex::he : on enregistre une demi-arete de reference par sommet,
        // seulement si ce sommet n'en a pas deja une.
        if (tabVertex[F[i][0]]->he == nullptr) tabVertex[F[i][0]]->he = HE0;
        if (tabVertex[F[i][1]]->he == nullptr) tabVertex[F[i][1]]->he = HE1;
        if (tabVertex[F[i][2]]->he == nullptr) tabVertex[F[i][2]]->he = HE2;

        // Face::he : une seule demi-arete de reference suffit
        tabFace[i]->he = HE0;

        tabHE[3*i]   = HE0;
        tabHE[3*i+1] = HE1;
        tabHE[3*i+2] = HE2;
    }

    std::cout << "Construction terminee : " << tabHE.size()
              << " half-edges crees." << std::endl;
}

// =====================================================================
// 5. RECHERCHE DES TWINS : trie les demi-aretes par cle (min, max) des
//    sommets qu'elles touchent, puis associe les paires consecutives
//    partageant la meme cle. Complexite O(N log N) au lieu de O(N^2).
// =====================================================================
struct EdgeKey {
    int a, b;         // a = min(origine, target), b = max(origine, target)
    HalfEdge* he;
};

void trouverTwins(std::vector<HalfEdge*>& tabHE)
{
    std::vector<EdgeKey> keys;
    keys.resize(tabHE.size());

    // etape 1 : construire les etiquettes
    for (size_t i = 0; i < tabHE.size(); ++i) {
        HalfEdge* he = tabHE[i];

        // Dans un triangle, la demi-arete precedente de "he" est he->next->next
        // (cycle de 3). Son arrivee est le depart de "he".
        int origine = he->next->next->target->id;
        int cible   = he->target->id;

        keys[i].a = std::min(origine, cible);
        keys[i].b = std::max(origine, cible);
        keys[i].he = he;
    }

    // etape 2 : trier par etiquette
    std::sort(keys.begin(), keys.end(), [](const EdgeKey& k1, const EdgeKey& k2) {
        if (k1.a != k2.a) return k1.a < k2.a;
        return k1.b < k2.b;
    });

    // etape 3 : parcourir et relier les paires consecutives de meme cle
    size_t i = 0;
    while (i < keys.size()) {
        if (i + 1 < keys.size() &&
            keys[i].a == keys[i+1].a &&
            keys[i].b == keys[i+1].b) {
            keys[i].he->twin   = keys[i+1].he;
            keys[i+1].he->twin = keys[i].he;
            i += 2;
        } else {
            keys[i].he->twin = nullptr;   // arete de bord
            i += 1;
        }
    }

    std::cout << "Recherche des twins terminee." << std::endl;
}

// =====================================================================
// MAIN : enchaine toutes les etapes sur un fichier .ply, puis affiche
// un recapitulatif pour verification visuelle.
// =====================================================================
int main() {
    std::vector<std::vector<float>> V;
    std::vector<std::vector<int>> F;

    parsePLY("fan.ply", V, F);

    std::vector<Vertex*> tabVertex;
    std::vector<Face*> tabFace;
    std::vector<HalfEdge*> tabHE;

    construireVertex(V, tabVertex);
    construireFace(F, tabFace);
    construireHalfEdges(F, tabVertex, tabFace, tabHE);
    trouverTwins(tabHE);

    std::cout << "\n--- Recapitulatif ---" << std::endl;
        for (size_t i = 0; i < tabHE.size(); ++i) {
        HalfEdge* he = tabHE[i];
        int origine = he->next->next->target->id;
        int cible   = he->target->id;

        std::cout << "HE" << i << " (" << origine << " -> " << cible << ") : ";

        if (he->twin == nullptr) {
            std::cout << "pas de twin (bord)" << std::endl;
        } else {
            // HalfEdge n'a pas d'id : on retrouve l'indice du twin dans tabHE
            size_t j = std::find(tabHE.begin(), tabHE.end(), he->twin) - tabHE.begin();
            std::cout << "twin = HE" << j << std::endl;
        }
    }
    return 0;
}
