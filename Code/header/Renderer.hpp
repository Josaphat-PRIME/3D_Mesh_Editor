#ifndef RENDERER_HPP
#define RENDERER_HPP

#include <vector>
#include "Mesh.hpp"

// Ouvre une fenetre OpenGL et affiche le maillage Half-Edge.
// Cette fonction BLOQUE jusqu'a la fermeture de la fenetre (ou la touche Echap).
// Le renderer ne fait que LIRE le maillage : il ne le modifie jamais.
void lancerAffichage(int argc, char** argv,
                     const std::vector<Face*>& faces,
                     const std::vector<Vertex*>& vertices);

#endif
