#ifndef COMMAND_HPP
#define COMMAND_HPP

#include "../header/Mesh.hpp"
#include <vector>
#include <iostream>

class Command {
public:
    virtual ~Command() {}
    virtual bool execute() = 0;
    virtual void undo() = 0;
};

// =========================================================================
// COMMANDE : FLIP EDGE (VERSION CORRIGÉE)
// =========================================================================
class FlipCommand : public Command {
private:
    Mesh* mesh;
    HalfEdge* he;
    
    // On sauvegarde l'état exact des pointeurs AVANT le flip
    Vertex* oldTarget;
    HalfEdge* oldNext;
    HalfEdge* oldPrevNext; 
    Face* oldFace;
    
    // Et pour le twin
    Vertex* oldTargetT;
    HalfEdge* oldNextT;
    HalfEdge* oldPrevNextT;
    Face* oldFaceT;

public:
    FlipCommand(Mesh* m, HalfEdge* h) : mesh(m), he(h) {
        if (he && he->twin) {
            HalfEdge* heT = he->twin;
            // Sauvegarde de he
            oldTarget = he->target;
            oldNext = he->next;
            oldPrevNext = he->next->next; // Le previous
            oldFace = he->face;
            
            // Sauvegarde de heT
            oldTargetT = heT->target;
            oldNextT = heT->next;
            oldPrevNextT = heT->next->next;
            oldFaceT = heT->face;
        }
    }

    bool execute() override {
        if (!mesh || !he) return false;
        return mesh->flipEdge(he);
    }

    void undo() override {
        if (!mesh || !he || !he->twin) return;
        
        HalfEdge* heT = he->twin;

        // On restaure TOUS les pointeurs d'origine
        he->target = oldTarget;
        he->next = oldNext;
        he->next->next = oldPrevNext;
        he->next->next->next = he;
        he->face = oldFace;
        he->next->face = oldFace;
        he->next->next->face = oldFace;

        heT->target = oldTargetT;
        heT->next = oldNextT;
        heT->next->next = oldPrevNextT;
        heT->next->next->next = heT;
        heT->face = oldFaceT;
        heT->next->face = oldFaceT;
        heT->next->next->face = oldFaceT;

        // On remet les twins
        he->twin = heT;
        heT->twin = he;
    }
};

// =========================================================================
// HISTORIQUE DES COMMANDES
// =========================================================================
class CommandHistory {
private:
    std::vector<Command*> pileUndo;
    std::vector<Command*> pileRedo;

public:
    void executer(Command* cmd) {
        if (!cmd->execute()) {
            delete cmd;
            return;
        }
        pileUndo.push_back(cmd);
        for (Command* c : pileRedo) delete c;
        pileRedo.clear();
    }

    void undo() {
        if (pileUndo.empty()) return;
        Command* cmd = pileUndo.back();
        pileUndo.pop_back();
        cmd->undo();
        pileRedo.push_back(cmd);
    }

    void redo() {
        if (pileRedo.empty()) return;
        Command* cmd = pileRedo.back();
        pileRedo.pop_back();
        cmd->execute();
        pileUndo.push_back(cmd);
    }

     // --- AJOUT : Vide l'historique (pour le Split et le Remove) ---
    void clear() {
        for (Command* c : pileUndo) delete c;
        for (Command* c : pileRedo) delete c;
        pileUndo.clear();
        pileRedo.clear();
    }

    ~CommandHistory() {
        for (Command* c : pileUndo) delete c;
        for (Command* c : pileRedo) delete c;
    }
};
// Dans Command.hpp, ajoute cette classe à la fin (avant le #endif)

class SplitCommand : public Command {
private:
    Mesh* mesh;
    HalfEdge* he;
public:
    SplitCommand(Mesh* m, HalfEdge* h) : mesh(m), he(h) {}

    bool execute() override {
        if (!mesh || !he) return false;
        return mesh->splitEdge(he);
    }

    void undo() override {
        std::cout << "Undo impossible pour le Split." << std::endl;
    }
};

//  ajout de la classe à la fin (avant le #endif)

class RemoveFaceCommand : public Command {
private:
    Mesh* mesh;
    HalfEdge* he;
public:
    RemoveFaceCommand(Mesh* m, HalfEdge* h) : mesh(m), he(h) {}

    bool execute() override {
        if (!mesh || !he) return false;
        return mesh->removeFace(he);
    }

    void undo() override {
        std::cout << "Undo impossible pour Remove Face." << std::endl;
    }
};
class AddFaceCommand : public Command {
private:
    Mesh* mesh;
    Vertex* v0; Vertex* v1; Vertex* v2;
public:
    AddFaceCommand(Mesh* m, Vertex* a, Vertex* b, Vertex* c) : mesh(m), v0(a), v1(b), v2(c) {}
    bool execute() override { return mesh->addFace(v0, v1, v2); }
    void undo() override { std::cout << "Undo impossible pour Add Face." << std::endl; }
};

class RemoveVertexCommand : public Command {
private:
    Mesh* mesh;
    Vertex* v;
public:
    RemoveVertexCommand(Mesh* m, Vertex* vert) : mesh(m), v(vert) {}
    bool execute() override { return mesh->removeVertex(v); }
    void undo() override { std::cout << "Undo impossible pour Remove Vertex." << std::endl; }
};
#endif