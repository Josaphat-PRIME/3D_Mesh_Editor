#ifndef MESH_HPP
#define MESH_HPP

#include <vector>

// Declarations anticipees : necessaires car les 3 classes se referencent
// mutuellement via des pointeurs.
class Vertex;
class Face;
class HalfEdge;

// Un sommet du maillage : une position + une demi-arete de reference.
class Vertex {
public:
    float x, y, z;
    HalfEdge* he;   // une demi-arete quelconque partant de ce sommet
    int id;         // numero du sommet (son indice dans le fichier source)
};

// Un triangle du maillage : une seule demi-arete de son contour suffit.
class Face {
public:
    HalfEdge* he;
};

// Le coeur de la structure : chaque demi-arete porte 4 pointeurs.
class HalfEdge {
public:
    Vertex* target;   // le sommet vers lequel elle pointe (son arrivee)
    Face* face;        // le triangle auquel elle appartient
    HalfEdge* next;    // la demi-arete suivante du meme triangle
    HalfEdge* twin;    // sa demi-arete jumelle (nullptr si bord du maillage)
    int id;            // numero de la demi-arete (son indice dans tabHE)
};

// Le maillage complet : les 3 listes qui contiennent tous les elements.
class Mesh {
public:
    std::vector<Vertex*>   vertices;
    std::vector<HalfEdge*> halfEdges;
    std::vector<Face*>     faces;
};

#endif
