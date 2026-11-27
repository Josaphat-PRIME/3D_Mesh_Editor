#include "../header/Mesh.hpp" // Adaptez le chemin si besoin (ex: "Mesh.hpp")
#include <iostream>

bool Mesh::flipEdge(HalfEdge* he)
{
    if (he == nullptr || he->twin == nullptr) {
        return false; // Impossible de flipper une arête de bord
    }

    HalfEdge* heT = he->twin;       
    HalfEdge* heNext = he->next;    
    HalfEdge* hePrev = heNext->next;
    HalfEdge* heTNext = heT->next;  
    HalfEdge* heTPrev = heTNext->next;

    Vertex* vA = hePrev->target; 
    Vertex* vB = heTPrev->target;
    Vertex* vC = heNext->target;
    Vertex* vD = heTNext->target;

    if (vC == vD) return false; // Évite un triangle plat

    // --- RECÂBLAGE DES POINTEURS ---
    
    // 1. On change les cibles
    he->target = vD;
    heT->target = vC;

    // 2. Triangle 1 (autour de he)
    he->next = heNext;
    heNext->next = hePrev;
    hePrev->next = he;

    // 3. Triangle 2 (autour de heT)
    heT->next = heTNext;
    heTNext->next = heTPrev;
    heTPrev->next = heT;

    // 4. Mise à jour des faces
    heNext->face = he->face;
    hePrev->face = he->face;
    
    heTNext->face = heT->face;
    heTPrev->face = heT->face;

    // 5. Mise à jour des sommets (Vertex::he)
    if (vA->he == hePrev) vA->he = heNext;
    if (vB->he == heNext) vB->he = heTPrev;
    
    return true;
}

// =========================================================================
// OPÉRATION TOPOLOGIQUE : EDGE SPLIT (Coupe d'arête)
// -------------------------------------------------------------------------
// Principe : On insère un nouveau sommet 'm' au milieu de l'arête [a,b].
// Les 2 triangles adjacents (f1 et f2) sont détruits et remplacés par 4
// triangles plus petits. C'est l'opération qui permet de densifier un maillage.
//
//             a                          a
//            / \                        /|\
//           /   \                      / | \
//          / f1  \        ==>         /  |  \
//         c-------b                  c---m---b
//          \ f2  /                    \  |  /
//           \   /                      \ | /
//            \ /                        \|/
//             d                          d
// =========================================================================
bool Mesh::splitEdge(HalfEdge* he)
{
    // --- SÉCURITÉ ---
    // On ne peut pas splitter une arête de bord (sans twin), car on ne
    // saurait pas comment reconstruire le triangle manquant de l'autre côté.
    if (!he || !he->twin) return false;

    // Récupération des 2 demi-arêtes de l'arête et de leurs faces
    HalfEdge* heT = he->twin;
    Face* f1 = he->face;
    Face* f2 = heT->face;

    // Récupération des 4 sommets du quadrilatère (a, b, c, d) :
    // - 'a' est l'origine de he (donc la cible de he->next->next)
    // - 'b' est la destination de he
    // - 'c' est le 3ème sommet de f1 (destination de he->next)
    // - 'd' est le 3ème sommet de f2 (destination de heT->next)
    Vertex* a = he->next->next->target;
    Vertex* b = he->target;
    Vertex* c = he->next->target;
    Vertex* d = heT->next->target;

    // =====================================================================
    // ÉTAPE 1 : CRÉATION DU NOUVEAU SOMMET 'm'
    // =====================================================================
    // Sa position est simplement le milieu de [a, b].
    // Il n'est encore relié à aucune arête (he = nullptr).
    Vertex* m = new Vertex;
    m->x = (a->x + b->x) * 0.5f;
    m->y = (a->y + b->y) * 0.5f;
    m->z = (a->z + b->z) * 0.5f;
    m->id = (int)vertices.size(); // Nouvel ID unique (à la fin du tableau)
    m->he = nullptr;
    vertices.push_back(m);

    // =====================================================================
    // ÉTAPE 2 : SAUVEGARDE DES ARÊTES EXTÉRIEURES
    // =====================================================================
    // Ce sont les 4 arêtes qui bordent le quadrilatère (a,b,c,d).
    // Elles existent déjà et ne doivent PAS être supprimées, seulement
    // recâblées pour pointer vers les nouveaux triangles.
    HalfEdge* ext_bc = he->next;         // b -> c (voisine de f1)
    HalfEdge* ext_ca = he->next->next;   // c -> a (voisine de f1)
    HalfEdge* ext_ad = heT->next;        // a -> d (voisine de f2)
    HalfEdge* ext_db = heT->next->next;  // d -> b (voisine de f2)

    // =====================================================================
    // ÉTAPE 3 : SUPPRESSION DES ANCIENNES ARÊTES CENTRALES
    // =====================================================================
    // L'arête [a,b] n'existe plus après le split. On la retire du vecteur
    // global "halfEdges" ET on libère sa mémoire avec delete.
    // On reconstruit un nouveau vecteur sans 'he' et 'heT' (méthode safe
    // pour éviter les décalages d'index pendant l'itération).
    std::vector<HalfEdge*> nouvelles;
    nouvelles.reserve(halfEdges.size() + 10);
    for (HalfEdge* h : halfEdges) {
        if (h != he && h != heT) {
            nouvelles.push_back(h);
        }
    }
    halfEdges = nouvelles;
    delete he;
    delete heT;

    // =====================================================================
    // ÉTAPE 4 : CRÉATION DES 2 NOUVELLES FACES
    // =====================================================================
    // On en a besoin de 2 de plus car 2 anciennes faces deviennent 4 nouvelles.
    // On garde f1 et f2 (réutilisées) et on crée f1_new et f2_new.
    Face* f1_new = new Face; f1_new->he = nullptr; faces.push_back(f1_new);
    Face* f2_new = new Face; f2_new->he = nullptr; faces.push_back(f2_new);

    // =====================================================================
    // ÉTAPE 5 : CRÉATION DES 12 NOUVELLES DEMI-ARÊTES
    // =====================================================================
    // Chaque nouveau triangle a 3 demi-arêtes : 3 * 4 = 12.
    // La lambda "createHE" facilite la création et l'ajout au vecteur global.
    auto createHE = [&](Vertex* v, Face* f) {
        HalfEdge* h = new HalfEdge;
        h->target = v;             // Le sommet vers lequel elle pointe
        h->face = f;               // La face à laquelle elle appartient
        h->twin = nullptr;         // Sera recâblé plus tard
        h->next = nullptr;         // Sera recâblé à l'étape 6
        h->id = (int)halfEdges.size();
        halfEdges.push_back(h);
        return h;
    };

    // --- Triangle f1a : a -> m -> c ---
    HalfEdge* he_am = createHE(m, f1_new); // a -> m
    HalfEdge* he_mc = createHE(c, f1_new); // m -> c
    HalfEdge* he_ca = createHE(a, f1_new); // c -> a

    // --- Triangle f1b : m -> b -> c ---
    HalfEdge* he_mb = createHE(b, f1);     // m -> b
    HalfEdge* he_bc = createHE(c, f1);     // b -> c
    HalfEdge* he_cm = createHE(m, f1);     // c -> m

    // --- Triangle f2a : b -> m -> d ---
    HalfEdge* he_bm = createHE(m, f2_new); // b -> m
    HalfEdge* he_md = createHE(d, f2_new); // m -> d
    HalfEdge* he_db = createHE(b, f2_new); // d -> b

    // --- Triangle f2b : m -> a -> d ---
    HalfEdge* he_ma = createHE(a, f2);     // m -> a
    HalfEdge* he_ad = createHE(d, f2);     // a -> d
    HalfEdge* he_dm = createHE(m, f2);     // d -> m

    // =====================================================================
    // ÉTAPE 6 : RECÂBLAGE DES POINTEURS "next"
    // =====================================================================
    // Chaque triangle doit former un cycle fermé : chaque demi-arête
    // pointe vers la suivante dans son propre triangle.
    // f1a : a->m, m->c, c->a
    he_am->next = he_mc; he_mc->next = he_ca; he_ca->next = he_am;
    // f1b : m->b, b->c, c->m
    he_mb->next = he_bc; he_bc->next = he_cm; he_cm->next = he_mb;
    // f2a : b->m, m->d, d->b
    he_bm->next = he_md; he_md->next = he_db; he_db->next = he_bm;
    // f2b : m->a, a->d, d->m
    he_ma->next = he_ad; he_ad->next = he_dm; he_dm->next = he_ma;

    // =====================================================================
    // ÉTAPE 7 : RECÂBLAGE DES "twins" INTERNES
    // =====================================================================
    // Les 3 nouvelles arêtes qui partent de 'm' vers les 4 sommets
    // (m-c, m-b, m-a) sont partagées entre deux nouveaux triangles.
    // Ex : he_mc (m->c dans f1a) est jumelle de he_cm (c->m dans f1b).
    he_mc->twin = he_cm; he_cm->twin = he_mc;
    he_mb->twin = he_bm; he_bm->twin = he_mb;
    he_ma->twin = he_am; he_am->twin = he_ma;

    // =====================================================================
    // ÉTAPE 8 : RECÂBLAGE DES "twins" EXTERNES
    // =====================================================================
    // Les 4 arêtes extérieures (b->c, c->a, a->d, d->b) pointaient
    // vers les anciennes faces f1/f2. Elles doivent maintenant pointer
    // vers nos nouvelles demi-arêtes correspondantes.
    // Ex : he_bc (b->c nouvelle dans f1b) prend le twin de l'ancienne
    // arête ext_bc qui existait déjà dans le maillage voisin.
    he_bc->twin = ext_bc; if (ext_bc) ext_bc->twin = he_bc;
    he_ca->twin = ext_ca; if (ext_ca) ext_ca->twin = he_ca;
    he_ad->twin = ext_ad; if (ext_ad) ext_ad->twin = he_ad;
    he_db->twin = ext_db; if (ext_db) ext_db->twin = he_db;

    // =====================================================================
    // ÉTAPE 9 : MISE À JOUR DES POINTEURS Face::he et Vertex::he
    // =====================================================================
    // Chaque face doit avoir une demi-arête de référence (n'importe laquelle).
    // Chaque sommet doit avoir une demi-arête partante (n'importe laquelle).
    f1->he = he_mb;      // f1 devient le triangle (m, b, c)
    f2->he = he_ma;      // f2 devient le triangle (m, a, d)
    f1_new->he = he_am;  // f1_new = triangle (a, m, c)
    f2_new->he = he_bm;  // f2_new = triangle (b, m, d)

    a->he = he_ca;
    b->he = he_bc;
    c->he = he_ca;
    d->he = he_ad;
    m->he = he_mc;

    std::cout << "Split effectue : nouveau sommet " << m->id << std::endl;
    return true;
}