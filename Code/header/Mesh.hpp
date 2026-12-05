#ifndef MESH_HPP
#define MESH_HPP

#include <vector>

class Vertex;
class Face;
class HalfEdge;

class Vertex {
public:
    float x, y, z;
    HalfEdge* he;   
    int id;         
};

class Face {
public:
    HalfEdge* he;
};

class HalfEdge {
public:
    Vertex* target;   
    Face* face;       
    HalfEdge* next;   
    HalfEdge* twin;   
    int id;           
};

class Mesh {
public:
    std::vector<Vertex*>   vertices;
    std::vector<HalfEdge*> halfEdges;
    std::vector<Face*>     faces;

    // --- NOUVELLE METHODE ---
    bool flipEdge(HalfEdge* he);
    bool splitEdge(HalfEdge* he);
    bool removeFace(HalfEdge* he); // <-- AJOUT : supprime les 2 faces autour de he
    bool addFace(Vertex* v0, Vertex* v1, Vertex* v2);
    bool removeVertex(Vertex* v);
};
    
#endif