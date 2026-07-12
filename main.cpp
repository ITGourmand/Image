#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <stdexcept>

// Remplace par les bons noms de tes headers si nécessaire
#include "Image.hpp"
#include "Pixel.hpp"
#include "Filter.hpp"
#include "FilterRemap.hpp" 

namespace {
    // Parse une unique couleur (soit #Hexa, soit (R,G,B))
    gd::Pixel parse_single_color(std::string str) {
        // Nettoyage de tous les espaces blancs pour éviter les crashs si l'utilisateur écrit (255, 0, 0)
        str.erase(std::remove_if(str.begin(), str.end(), ::isspace), str.end());
        
        if (str.empty()) {
            throw std::runtime_error("Une chaîne de couleur est vide.");
        }

        // Cas 1 : Format Hexadécimal (commence par #)
        if (str[0] == '#') {
            return gd::Pixel(str);
        }
        
        // Cas 2 : Format RGB entre parenthèses (commence par_()
        if (str[0] == '(') {
            int r = 0, g = 0, b = 0;
            // Extraction sécurisée des 3 entiers
            if (std::sscanf(str.c_str(), "(%d,%d,%d)", &r, &g, &b) == 3) {
                // Validation des plages de valeurs [0-255]
                if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) {
                    throw std::runtime_error("Valeurs RGB hors de la plage [0-255] : " + str);
                }
                return gd::Pixel(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
            }
        }

        throw std::runtime_error("Format de couleur non reconnu (attendu : #Hexa ou (R,G,B)) -> " + str);
    }

    // Découpe l'argument au niveau du point '.' pour créer la règle de la palette
    void parse_and_register_rule(const std::string& arg, gd::ColorMapping& palette) {
        size_t dot_pos = arg.find('.');
        if (dot_pos == std::string::npos) {
            throw std::runtime_error("Règle invalide (il manque le point '.' de séparation) -> " + arg);
        }

        std::string src_part = arg.substr(0, dot_pos);
        std::string tgt_part = arg.substr(dot_pos + 1);

        gd::Pixel src_pixel = parse_single_color(src_part);
        gd::Pixel tgt_pixel = parse_single_color(tgt_part);

        palette[src_pixel] = tgt_pixel;
    }
}

int main(int argc, char* argv[]) {
    // Vérification des arguments minimums (programme, input, output, au moins 1 règle)
    if (argc < 4) {
        std::cout << "===========================================================\n";
        std::cout << "   Convertisseur de Palette Graphique (Oklab + Mixbox)    \n";
        std::cout << "===========================================================\n\n";
        std::cout << "Usage :\n";
        std::cout << "  " << argv[0] << " <image_entree> <image_sortie> \"<regle1>\" \"<regle2>\" ...\n\n";
        std::cout << "Formats des règles admis (Entourez TOUJOURS de guillemets \"\") :\n";
        std::cout << "  - En Hexa :   \"#FF0000.#00FF00\"       (Rouge devient Vert)\n";
        std::cout << "  - En RGB :    \"(255,0,0).(0,255,0)\"   (Idem en RGB)\n";
        std::cout << "  - Mélangé :   \"(255,255,255).#000000\" (Blanc devient Noir)\n\n";
        std::cout << "Exemple concret :\n";
        std::cout << "  " << argv[0] << " input.png output.png \"#1a1a1a.(255,0,0)\" \"(255,255,255).#FCE14B\"\n";
        return 1;
    }

    std::string input_path  = argv[1];
    std::string output_path = argv[2];
    gd::ColorMapping palette;

    try {
        std::cout << "[1/4] Analyse de la palette de remappage..." << std::endl;
        for (int i = 3; i < argc; ++i) {
            parse_and_register_rule(argv[i], palette);
        }
        std::cout << "   -> " << palette.size() << " règle(s) enregistrée(s) avec succès." << std::endl;

        std::cout << "[2/4] Chargement de l'image source : " << input_path << "..." << std::endl;
        gd::Image img = gd::Image::Load(input_path);
        if (img.IsEmpty()) {
            std::cerr << "Erreur : Impossible de lire l'image ou fichier vide.\n";
            return 1;
        }

        std::cout << "[3/4] Application du filtre RemapPalette (Tolérance par défaut : 45.0)..." << std::endl;
        float tolerance = 45.0f; // Tu peux la changer ou l'ajouter en paramètre optionnel si tu veux
        
        // useCache = true est fortement recommandé ici pour ne pas recalculer l'Oklab 
        // sur des millions de pixels identiques.
        img.ApplyFilter(gd::Filters::PaletteRemap(palette, tolerance), true);

        std::cout << "[4/4] Écriture du résultat : " << output_path << "..." << std::endl;
        if (!img.Save(output_path)) {
            std::cerr << "Erreur : Échec lors de la sauvegarde de l'image de sortie.\n";
            return 1;
        }

        std::cout << "\n✨ Opération terminée avec succès ! Ouvrez " << output_path << " pour voir le résultat." << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "\n❌ Erreur Critique lors du traitement : " << e.what() << "\n";
        return 1;
    }

    return 0;
}