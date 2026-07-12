{
  description = "Environnement de dev C/C++";

  inputs = {
    nixpkgs.url = "github:nixos/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = nixpkgs.legacyPackages.${system};
      in {
        devShells.default = pkgs.mkShell {
          buildInputs = with pkgs; [
            gcc
            gnumake
            cmake
            gdb
            emscripten
            # ─── AJOUTE TES LIBS ICI (ex: boost, opencv, libGL) ───
            
          ];
          
          shellHook = ''
            echo "❄️ Environnement C/C++ chargé !"
          '';
        };
      });
}
