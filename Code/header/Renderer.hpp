#ifndef RENDERER_HPP
#define RENDERER_HPP

#include <vector>
#include "Mesh.hpp"
#include "Command.hpp" 

void lancerAffichage(int argc, char** argv,
                     const std::vector<Face*>& faces,
                     const std::vector<Vertex*>& vertices,
                     const std::vector<HalfEdge*>& halfEdges,
                     Mesh* mesh,
                     CommandHistory* history); 

#endif