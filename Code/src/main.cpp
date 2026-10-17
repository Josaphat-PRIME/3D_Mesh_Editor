#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>

#include "../header/Mesh.hpp"
#include "../header/Renderer.hpp"


// PARSING : lit un fichier .ply ASCII et remplit V (positions brutes)
//    et F (triangles bruts, sous forme d'indices de sommets).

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

    //  header qui nous aide a avoir le nombre de sommet et de face au debut du doc
    while (std::getline(file, ligne)) {
        std::istringstream iss(ligne);
        std::string mot;
        iss >> mot;

        if (mot == "element") {
            std::string type;
            int n = 0;
            iss >> type >> n;
            if (type == "vertex") nbVertex = n;
            else if (type == "face") nbFace = n;
        }

        if (ligne == "end_header") {
            break;
        }
    }

    // on enregistre les sommets sommets 
    for (int i = 0; i < nbVertex; ++i) {
        std::getline(file, ligne);
        std::istringstream iss(ligne);
        float x = 0, y = 0, z = 0;
        iss >> x >> y >> z;
        V.push_back({x, y, z});
    }

    // enregistre les face
    for (int i = 0; i < nbFace; ++i) {
        std::getline(file, ligne);
        std::istringstream iss(ligne);
        int count = 0;
        iss >> count;

        std::vector<int> face;
        for (int j = 0; j < count; ++j) {
            int idx = -1;
            iss >> idx;
            face.push_back(idx);
        }

        // on verifie que toutes les faces traites sont triangulaires
        bool valide = (count == 3);
        for (size_t j = 0; j < face.size(); ++j) {
            if (face[j] < 0 || face[j] >= nbVertex) valide = false;
        }

        if (valide) {
            F.push_back(face);
        } else {
            std::cout << "Face " << i << " ignoree (pas un triangle valide)." << std::endl;
        }
    }

    file.close();
    std::cout << "Parsing termine : " << V.size() << " sommets, "
              << F.size() << " faces." << std::endl;
}


//  CONSTRUCTION DES VERTEX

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


//  CONSTRUCTION DES FACE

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


// 4. CONSTRUCTION DES HALFEDGE : 3 demi-aretes par triangle.
//    Le twin reste a nullptr ici ; il est rempli par trouverTwins().

void construireHalfEdges(const std::vector<std::vector<int>>& F,
                         std::vector<Vertex*>& tabVertex,
                         std::vector<Face*>& tabFace,
                         std::vector<HalfEdge*>& tabHE)
{
    tabHE.resize(3 * F.size());

    for (size_t i = 0; i < F.size(); ++i) {
        HalfEdge* HE0 = new HalfEdge;
        HalfEdge* HE1 = new HalfEdge;
        HalfEdge* HE2 = new HalfEdge;

        // target, chaque demi-arete pointe vers le sommet SUIVANT du triangle
        HE0->target = tabVertex[F[i][1]];
        HE1->target = tabVertex[F[i][2]];
        HE2->target = tabVertex[F[i][0]];

        // next , les 3 demi-aretes bouclent autour du triangle
        HE0->next = HE1;
        HE1->next = HE2;
        HE2->next = HE0;

        // twin , inconnu pour l'instant
        HE0->twin = nullptr;
        HE1->twin = nullptr;
        HE2->twin = nullptr;

        // face , les 3 demi-aretes appartiennent au meme triangle
        HE0->face = tabFace[i];
        HE1->face = tabFace[i];
        HE2->face = tabFace[i];

        // numeros qui ne serront utiles quand on va chercher twin 
        HE0->id = (int)(3 * i);
        HE1->id = (int)(3 * i + 1);
        HE2->id = (int)(3 * i + 2);

        // Vertex::he : une demi-arete PARTANT du sommet, si pas deja renseignee
        if (tabVertex[F[i][0]]->he == nullptr) tabVertex[F[i][0]]->he = HE0;
        if (tabVertex[F[i][1]]->he == nullptr) tabVertex[F[i][1]]->he = HE1;
        if (tabVertex[F[i][2]]->he == nullptr) tabVertex[F[i][2]]->he = HE2;

        // Face::he : une seule demi-arete de reference suffit
        tabFace[i]->he = HE0;

        tabHE[3 * i]     = HE0;
        tabHE[3 * i + 1] = HE1;
        tabHE[3 * i + 2] = HE2;
    }

    std::cout << "Construction terminee : " << tabHE.size()
              << " demi-aretes creees." << std::endl;
}


//  RECHERCHE DES TWINS : on trie les demi-aretes par cle (min, max) des
//    deux sommets qu'elles relient ; deux demi-aretes consecutives de meme
//    cle sont jumelles. Complexite O(N log N).

struct EdgeKey {
    int a, b;
    HalfEdge* he;
};

bool comparerCles(const EdgeKey& k1, const EdgeKey& k2)
{
    if (k1.a != k2.a) return k1.a < k2.a;
    return k1.b < k2.b;
}

void trouverTwins(std::vector<HalfEdge*>& tabHE)
{
    std::vector<EdgeKey> keys(tabHE.size());

    for (size_t i = 0; i < tabHE.size(); ++i) {
        HalfEdge* he = tabHE[i];

        // Origine de he = arrivee de la demi-arete PRECEDENTE (next->next).
        int origine = he->next->next->target->id;
        int cible   = he->target->id;

        keys[i].a  = std::min(origine, cible);
        keys[i].b  = std::max(origine, cible);
        keys[i].he = he;
    }

    std::sort(keys.begin(), keys.end(), comparerCles);

    size_t i = 0;
    while (i < keys.size()) {
        if (i + 1 < keys.size() &&
            keys[i].a == keys[i + 1].a &&
            keys[i].b == keys[i + 1].b) {
            keys[i].he->twin     = keys[i + 1].he;
            keys[i + 1].he->twin = keys[i].he;
            i += 2;
        } else {
            keys[i].he->twin = nullptr;   // arete de bord
            i += 1;
        }
    }
}


//  RESUME EN CONSOLE : permet de verifier le maillage avant l'affichage(uniquement les petits maillages).
//    Un maillage ferme (cube, tetraedre) doit avoir 0 demi-arete de bord.

void afficherResume(const std::vector<HalfEdge*>& tabHE)
{
    size_t bord = 0;
    for (size_t i = 0; i < tabHE.size(); ++i) {
        if (tabHE[i]->twin == nullptr) bord++;
    }
    std::cout << "Twins : " << (tabHE.size() - bord) << " demi-aretes appariees, "
              << bord << " de bord." << std::endl;

    // Detail pour les petits maillages seulement
    if (tabHE.size() <= 40) {
        for (size_t i = 0; i < tabHE.size(); ++i) {
            HalfEdge* he = tabHE[i];
            std::cout << "HE" << he->id << " ("
                      << he->next->next->target->id << " -> " << he->target->id << ") : ";
            if (he->twin == nullptr) std::cout << "bord" << std::endl;
            else                     std::cout << "twin = HE" << he->twin->id << std::endl;
        }
    }
}


// MAIN : donnees -> structure Half-Edge -> affichage.
// Utilisation :  ./editeur fichier.ply   (par defaut : fan.ply)

int main(int argc, char** argv)
{
    const char* chemin = (argc > 1) ? argv[1] : "fan.ply";

    std::vector<std::vector<float>> V;
    std::vector<std::vector<int>>   F;
    parsePLY(chemin, V, F);

    if (V.empty() || F.empty()) {
        std::cout << "Rien a afficher : fichier vide ou invalide." << std::endl;
        return 1;
    }

    std::vector<Vertex*>   tabVertex;
    std::vector<Face*>     tabFace;
    std::vector<HalfEdge*> tabHE;

    construireVertex(V, tabVertex);
    construireFace(F, tabFace);
    construireHalfEdges(F, tabVertex, tabFace, tabHE);
    trouverTwins(tabHE);
    afficherResume(tabHE);

    // Affichage : bloque jusqu'a la fermeture de la fenetre.
    lancerAffichage(argc, argv, tabFace, tabVertex);

    // Liberation de la memoire allouee avec "new".
    for (size_t i = 0; i < tabVertex.size(); ++i) delete tabVertex[i];
    for (size_t i = 0; i < tabFace.size(); ++i)   delete tabFace[i];
    for (size_t i = 0; i < tabHE.size(); ++i)     delete tabHE[i];

    return 0;
}
