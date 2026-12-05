#include "../header/parsePly.hpp" 

#include <iostream>
#include <fstream>
#include <sstream>

void parsePLY(
    const std::string& filename,
    std::vector<std::vector<float>>& V,
    std::vector<std::vector<int>>& F
) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cout << "Erreur : impossible d'ouvrir " << filename << std::endl;
        return;
    }

    std::string ligne;
    int nbVertex = 0;
    int nbFace = 0;
    bool headerFini = false;

    // 1. Lecture du header
    while (std::getline(file, ligne)) {
        // Supprimer le retour chariot de Windows (\r)
        if (!ligne.empty() && ligne.back() == '\r') ligne.pop_back();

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
        else if (mot == "comment") {
            continue; // on ignore les commentaires
        }

        if (mot == "end_header") {
            headerFini = true;
            break;
        }
    }

    if (!headerFini) {
        std::cout << "Erreur : header PLY invalide (end_header manquant)." << std::endl;
        return;
    }

    std::cout << "Header lu : " << nbVertex << " sommets, " << nbFace << " faces." << std::endl;

    // 2. Lecture des sommets
    V.reserve(nbVertex);
    for (int i = 0; i < nbVertex; ++i) {
        if (!std::getline(file, ligne)) break;
        if (!ligne.empty() && ligne.back() == '\r') ligne.pop_back();
        
        std::istringstream iss(ligne);
        double x = 0.0, y = 0.0, z = 0.0;
        // On lit en double pour gérer les "property double" de Spanner.ply
        iss >> x >> y >> z;
        V.push_back({ (float)x, (float)y, (float)z });
    }

    // 3. Lecture des faces
    F.reserve(nbFace);
    int facesIgnorees = 0;
    for (int i = 0; i < nbFace; ++i) {
        if (!std::getline(file, ligne)) break;
        if (!ligne.empty() && ligne.back() == '\r') ligne.pop_back();
        
        std::istringstream iss(ligne);
        int count = 0;
        iss >> count; // Le "3" de "property list uchar int"

        std::vector<int> face;
        bool valide = (count == 3); // On ne garde que les triangles

        for (int j = 0; j < count; ++j) {
            unsigned int idx = 0;
            iss >> idx; // Les indices peuvent être des uint
            
            if (idx >= (unsigned int)nbVertex) valide = false;
            face.push_back((int)idx);
        }

        if (valide) {
            F.push_back(face);
        } else {
            facesIgnorees++;
        }
    }

    file.close();
    std::cout << "Parsing termine : " << V.size() << " sommets, "
              << F.size() << " faces valides.";
    if (facesIgnorees > 0) {
        std::cout << " (" << facesIgnorees << " faces ignorees).";
    }
    std::cout << std::endl;
}

