#ifndef RENDERER_HPP
#define RENDERER_HPP

#include <vector>
#include "../header/Mesh.hpp"

/*
ici nous ouvrons une fenetre et nous affichons le maillage halfedge
et le renderer ne fait que lire le maillage et ne la modifie pas
*/

#include "../header/Command.hpp" // AJOUT

void lancerAffichage(int argc, char** argv,
                     const std::vector<Face*>& faces,
                     const std::vector<Vertex*>& vertices,
                     const std::vector<HalfEdge*>& halfEdges,
                     Mesh* mesh,
                     CommandHistory* history); 

#endif