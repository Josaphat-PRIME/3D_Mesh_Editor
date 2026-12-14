#pragma once

#include <string>
#include "../header/Mesh.hpp"

// Enregistre le maillage dans le dossier "save/<filename>"
// Exemple : saveToPly(monMaillage, "resultat.ply");
bool saveToPly(const Mesh& mesh, const std::string& filename);