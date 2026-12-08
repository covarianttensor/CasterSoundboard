{
  description = "Caster Soundboard - Touch-first soundboard for live broadcasts and podcasts";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    let
      mkVersion = lib:
        let
          baseVersion =
            if builtins.pathExists ./VERSION
            then lib.strings.removeSuffix "\n" (builtins.readFile ./VERSION)
            else "0.0.0";
        in
        if (self ? tag) then self.tag
        else if (self ? shortRev) then "${baseVersion}-dev+${self.shortRev}"
        else if (self ? dirtyShortRev) then "${baseVersion}-dev+${self.dirtyShortRev}"
        else "${baseVersion}-dev";

      perSystemOutputs = flake-utils.lib.eachSystem [ "x86_64-linux" "aarch64-linux" ] (system:
        let
          pkgs = import nixpkgs { inherit system; };
          version = mkVersion pkgs.lib;
        in
        {
          packages.default = pkgs.callPackage ./default.nix { inherit version; };
          packages.castersoundboard = self.packages.${system}.default;
          packages.caster-soundboard = self.packages.${system}.default;

          apps.default = {
            type = "app";
            program = "${self.packages.${system}.default}/bin/CasterSoundboard";
          };

          devShells.default = pkgs.mkShell {
            inputsFrom = [ self.packages.${system}.default ];
            packages = with pkgs; [
              qt6.qttools
            ];
          };
        }
      );
    in
    perSystemOutputs // {
      overlays.default = final: _prev: {
        castersoundboard = final.callPackage ./default.nix {
          version = mkVersion final.lib;
        };
      };
    };
}
