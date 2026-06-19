#include "Image.hpp"
#include "Pixel.hpp"
#include "Filter.hpp"
#include "Transformer.hpp"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cout << "Usage: " << argv[0] << " <Entree1> <Entree2> [image_sortie.png]\n";
        return 1;
    }

    std::string input1 = argv[1];
    std::string input2 = argv[2];
    std::string outputFilename = (argc >= 4) ? argv[3] : "color_result.png";

    try {
        
        gd::Image img1 = gd::Image::Load(input1);
        gd::Image img2 = gd::Image::Load(input2);
        gd::Image finalImage;

        bool isImg1 = !img1.IsEmpty();
        bool isImg2 = !img2.IsEmpty();

        if (isImg1 && isImg2) {
            finalImage = img1.GetTransformed(gd::Transformers::Merge(img2, 0.5f));
        } 
        
        else if (isImg1 && !isImg2) {
            finalImage = img1.GetFiltered(gd::Filters::MergeColor(gd::Pixel(input2), 0.5f));
        } 
        
        else if (!isImg1 && isImg2) {
            finalImage = img2.GetFiltered(gd::Filters::MergeColor(gd::Pixel(input1), 0.5f));
        } 
        
        else {
            gd::Pixel color1(input1);
            gd::Pixel color2(input2);

            
            gd::Image blockLeft(64, 64, color1);
            gd::Image blockMiddle(64, 64, gd::PixelLerp(color1, color2, 0.5f));
            gd::Image blockRight(64, 64, color2);

            
            finalImage = blockLeft.GetTransformed(gd::Transformers::Append(blockMiddle))
                                  .GetTransformed(gd::Transformers::Append(blockRight));
        }

        
        if (finalImage.Save(outputFilename)) {
            std::cout << "Succes ! L'image a ete enregistree sous : " << outputFilename << "\n";
        } else {
            std::cerr << "Erreur : Impossible d'enregistrer l'image finale.\n";
            return 1;
        }

    } catch (const std::exception& e) {
        std::cerr << "Une erreur est survenue : " << e.what() << "\n";
        return 1;
    }

    return 0;
}