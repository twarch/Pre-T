# Pre-T

Plugin VST3 / AU (Mac Apple Silicon + Windows) : prampli double triode, modele de circuit complet
(MNA + methode DK, Newton par echantillon : 4 triodes 12AU7, 2 transformateurs a flux non lineaire),
derive du schema du Gyraf Gyratec IX (G9).

- Modele **Neutral** (defaut) : transformateurs propres, pour le bus master.
- Modele **Faithful** : mesures du G9 d'origine (en cours de calage).
- Transformateurs OEP ou Lundahl, entree Mic / Line, low cut a condensateurs (80 / 160 Hz), Drive, Gain 1-11, Output 0-10.
- Modes Stereo (lie), L/R, M/S. Oversampling 1x/2x/4x, qualite Max/Normal/Eco. Auto gain.
- Latence : 0 (1x), 31 (2x) ou 47 (4x) echantillons, annoncee a l'hote.

## Compilation

Tout se fait via GitHub Actions (onglet Actions : artefacts, et release a chaque push sur `main`).
En local : `cmake -B build && cmake --build build --config Release`.

## Mac : premiere ouverture

Le plugin est signe en ad-hoc (pas de compte developpeur). Apres telechargement :

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Pre-T.vst3"
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Pre-T.component"

## Regeneration du moteur

`Source/G9Gen.h` est genere depuis le netlist Python : `python3 tools/gen_cpp.py`.

## Licence

JUCE est sous AGPLv3 (ou licence commerciale). Usage perso et partage gratuit du code source : OK.
