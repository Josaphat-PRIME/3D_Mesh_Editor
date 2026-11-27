#ifndef RENDERER_HPP
#define RENDERER_HPP

#include <vector>
#include "Mesh.hpp"
<<<<<<< HEAD
/*
ici nous ouvrons une fenetre et nous affichons le maillage halfedge
et le renderer ne fait que lire le maillage et ne la modifie pas
*/
=======
#include "Command.hpp" // AJOUT
>>>>>>> 60f333f (ajout de version avec les deux premieres fonctionalites)

void lancerAffichage(int argc, char** argv,
                     const std::vector<Face*>& faces,
                     const std::vector<Vertex*>& vertices,
                     const std::vector<HalfEdge*>& halfEdges,
                     Mesh* mesh,
                     CommandHistory* history); // AJOUT

#endif