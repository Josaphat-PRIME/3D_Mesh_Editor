
#include "../header/save.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

bool saveToPly(const Mesh& mesh, const std::string& filename)
{
    // 1. Créer le dossier "save" s'il n'existe pas
    const fs::path dossierSave = "../../Code/3D_Files";
    std::error_code ec;
    fs::create_directories(dossierSave, ec);
    if (ec) {
        std::cerr << "Erreur : impossible de creer le dossier 'save' ("
                  << ec.message() << ")" << std::endl;
        return false;
    }

    // 2. Construire le chemin complet (ajoute .ply si manquant)
    std::string nomFinal = filename;
    if (nomFinal.size() < 4 || nomFinal.substr(nomFinal.size() - 4) != ".ply") {
        nomFinal += ".ply";
    }
    fs::path cheminComplet = dossierSave / nomFinal;

    std::ofstream file(cheminComplet);
    if (!file.is_open()) {
        std::cerr << "Erreur : impossible de creer le fichier " << cheminComplet << std::endl;
        return false;
    }

    // 3. Filtrer les faces valides du maillage
    std::vector<const Face*> validFaces;
    validFaces.reserve(mesh.faces.size());
    for (const Face* f : mesh.faces) {
        if (f && f->he && f->he->next && f->he->next->next) {
            validFaces.push_back(f);
        }
    }

    // 4. En-tête PLY ASCII (compatible avec ton parsePLY)
    file << "ply\n";
    file << "format ascii 1.0\n";
    file << "element vertex " << mesh.vertices.size() << "\n";
    file << "property float x\n";
    file << "property float y\n";
    file << "property float z\n";
    file << "element face " << validFaces.size() << "\n";
    file << "property list uchar int vertex_indices\n";
    file << "end_header\n";

    // 5. Écriture des sommets + mappage Pointeur -> Index (0 à N-1)
    std::unordered_map<const Vertex*, int> vertexToIndex;
    vertexToIndex.reserve(mesh.vertices.size());

    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        const Vertex* v = mesh.vertices[i];
        vertexToIndex[v] = static_cast<int>(i);
        file << v->x << " " << v->y << " " << v->z << "\n";
    }

    // 6. Écriture des faces triangulaires
    for (const Face* f : validFaces) {
        const HalfEdge* h0 = f->he;
        const HalfEdge* h1 = h0->next;
        const HalfEdge* h2 = h1->next;

        int i0 = vertexToIndex.at(h2->target);
        int i1 = vertexToIndex.at(h0->target);
        int i2 = vertexToIndex.at(h1->target);

        file << "3 " << i0 << " " << i1 << " " << i2 << "\n";
    }

    file.close();
    std::cout << "Maillage sauvegarde dans " << cheminComplet
              << " (" << mesh.vertices.size() << " sommets, "
              << validFaces.size() << " faces)." << std::endl;
    return true;
}