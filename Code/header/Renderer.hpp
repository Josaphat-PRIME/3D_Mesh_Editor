#ifndef RENDERER_HPP
#define RENDERER_HPP

#include <vector>
#include "Mesh.hpp"
/*
ici nous ouvrons une fenetre et nous affichons le maillage halfedge
et le renderer ne fait que lire le maillage et ne la modifie pas
*/

void lancerAffichage(int argc, char** argv,
                     const std::vector<Face*>& faces,
                     const std::vector<Vertex*>& vertices);

#endif
