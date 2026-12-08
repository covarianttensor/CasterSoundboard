{ lib
, stdenv
, cmake
, ninja
, pkg-config
, qt6
, ffmpeg
, pulseaudio
, systemd
, version ? (
    if builtins.pathExists ./VERSION
    then lib.strings.removeSuffix "\n" (builtins.readFile ./VERSION)
    else "0.0.0"
  )
}:

stdenv.mkDerivation rec {
  pname = "caster-soundboard";
  inherit version;

  src = ./.;

  nativeBuildInputs = [
    cmake
    ninja
    pkg-config
    qt6.wrapQtAppsHook
  ];

  buildInputs = [
    qt6.qtbase
    qt6.qtdeclarative
    qt6.qtmultimedia
    qt6.qtwayland
  ];

  cmakeFlags = [
    "-DCMAKE_BUILD_TYPE=Release"
    "-DBUILD_TESTING=OFF"
    "-DCASTER_VERSION=${version}"
  ];

  # Provide runtime utilities without overriding matching host system tools (e.g. systemd/pactl)
  qtWrapperArgs = [
    "--suffix PATH : ${lib.makeBinPath [ ffmpeg pulseaudio systemd ]}"
  ];

  meta = with lib; {
    description = "A touch-first soundboard for hot-keying and playing audio sound effects and music tracks";
    homepage = "https://github.com/covarianttensor/CasterSoundboard";
    license = licenses.lgpl3Plus;
    platforms = platforms.linux;
    mainProgram = "CasterSoundboard";
  };
}
