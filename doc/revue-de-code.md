# Revue de code du projet (8 décembre 2026)

Relecture de tout le code (hors `vidstab`) par cinq lectures parallèles : `core/vfx`,
`core/engine`, `core/input` + `core/output` + `core/audioout` + `core/afx`, `app/gui`
(+ filtres) et fichier projet, `app/timeline` + `app/animation`. Aucun code n'a été
modifié : ce fichier est la liste de travail.

Légende de confiance :
- **vérifié** : le point a été recontrôlé dans le source après la relecture ;
- **confirmé** : la relecture a lu le code et le défaut y est ;
- **plausible** : le défaut est dans le code, mais le scénario utilisateur n'est pas reproduit.

Les numéros de ligne sont ceux du commit `a92f675`.

## Lots proposés pour commencer

1. **Faciles et sûrs** : G6 (piste inchangée), M-Engine-5 (`|=`), G2 (validation du fichier projet),
   G1 (descripteur GLCustom), M-Engine-2 (copie de `Transition`), M-Engine-3 (fuite de vignette),
   le `lastMsg` masqué (M-Engine-4), `skipFrame` (G5).
2. **Annulation** : paramètres bruts de l'effet Custom, clés marquées décalées, suppression de timeline.
3. **Verrous et threads** : `scene->mutex` sur `addTrack`/`removeTrack`/`setProfile`/`loadPreview`,
   `StabilizeCollection`, destructeurs sans `wait()`.
4. **Décodage** : EAGAIN audio, `haveAudio`/`haveVideo`, `getAudioFrame` en fin de flux.
5. **Divers mineurs** (liste en fin de fichier).

---

## Graves

### G1. Deux clips Custom avec des shaders différents partagent la même chaîne — vérifié, CORRIGÉ
`core/vfx/glcustom.cpp:70-82`. Le descripteur est « GLCustom <version> », avec un compteur de
version propre à chaque instance. Deux clips Custom ont donc le descripteur « GLCustom 1 » ; le
compositeur (`composer.cpp` ~811, `currentDescriptor != movitChain.descriptor`) réutilise la chaîne
construite avec l'autre shader.
Correction faite : le descripteur contient le MD5 du texte du shader (calculé quand il change) ;
`ok |=` devenu `ok &=` dans `process()`. Test : `TestEffects::customShadersHaveTheirOwnDescriptor`.

### G2. Fichier projet : numéro de piste, cycles, valeurs — vérifié (piste), CORRIGÉ
`app/gui/projectfile.cpp:362-367` et `375-396`.
- `Track<N>` n'est pas validé : `Track-1` donne `tracks[-1]` dans `Scene::canMove` →
  `checkPlacement` (crash) ; `Track999999999` alloue autant de pistes ; une scène sans `Track` a 0 piste.
- Aucune détection de cycle entre timelines (une timeline qui s'affiche elle-même) : récursion
  infinie dans `Scene::shows`, dépassement de pile. Identifiants de scène en double non contrôlés non plus.
- Les valeurs numériques lues ne sont pas validées : NaN, durées négatives, vitesse, fps NaN qui
  passe les tests de plage.
Correction faite (`projectfile.cpp`, `xmlizer.cpp`) :
- numéro de piste dans 0..255, sinon `readError` et la piste est ignorée ; une scène sans piste en reçoit une ;
- `ProjectFile::breakTimelineCycles()` : parcours en profondeur après la lecture des scènes, les clips qui
  ferment une boucle (y compris une timeline qui se montre elle-même) sont supprimés, `readError` est positionné ;
- identifiant de scène déjà pris : `readError`, la scène en reçoit un nouveau à sa création comme source ;
- `XMLizer::number()` : « nan » et « inf » ne sont plus lus comme des nombres (en-tête fps et sar, sources,
  zones, filtres, paramètres PDOUBLE et PINPUTDOUBLE) ;
- clip : position négative ou non finie, durée ≤ 0 ou non finie, début non fini → clip refusé ; vitesse bornée à ±10
  (au moins 0,01 en valeur absolue), comme le menu ; transition de durée non finie ou négative refusée.
Tests : `TestProject::headerNumbersMustBeNumbers`, `trackNumbersAreChecked`,
`clipsWhichCannotBePlacedAreRefused`, `timelinesShowingThemselvesAreBroken`,
`duplicateTimelineIdsAreMadeDifferent` (tous échouent avec l'ancien chargeur, l'un par un signal 11).
Pas fait : les valeurs des autres types de paramètres, le SAR de la boîte de profil (M-GUI-3) et le shader
Custom manquant (M-GUI-2).

### G3. Suppression d'une timeline : piles d'annulation des autres timelines — vérifié, CORRIGÉ
`app/gui/topwindow.cpp:1742-1783` (`deleteTimeline`). Les piles d'annulation des autres timelines
gardent des `Clip*` dont la `Source` est libérée par `~Scene` (les clips ne tiennent pas de
référence à la source, `Source::timeline` n'est jamais remis à NULL). Undo ou redo ensuite :
accès à de la mémoire libérée.
Correction : vider les piles d'annulation concernées, ou garder une référence à la source.

Correction faite : chaque `Scene` note dans `shownIn` les timelines qui ont eu un de ses clips
(`Scene::addClip`) ; `deleteTimeline` vide la pile d'annulation de celles qui restent avant de libérer
la scène. La suppression n'est pas annulable, la question le dit déjà. Test
`TestTimelines::historyOfAnotherTimelineDoesNotKeepADeletedOne` (échoue sans la correction).

### G4. Annulation des paramètres de l'effet Custom — confirmé (pointeurs pendants), CORRIGÉ
`app/timeline/undoeffectanim.h:12-60`, `undoeffectparam.h:12-70`, `timeline.cpp:2998-3000` et
`3020-3032`, avec `core/vfx/glcustom.cpp:42-47` et `core/engine/filter.cpp:80-91`.
`UndoEffectAnim`, `UndoEffectParam` et `AnimItem::committed` gardent des `Parameter*` bruts.
`GLCustom::setCustomParams()` fait `removeParameters(&shaderParams)` (qui les `delete`) et en crée
de nouveaux à chaque édition du texte du shader, et à l'annulation d'une telle édition.
Scénario : curseur `//PARAM ... TRUE` modifié (ou animé) ; édition du texte du shader ; Ctrl+Z de
l'édition ; Ctrl+Z encore : écriture dans de la mémoire libérée. `UndoEffectParam::mergeWith` et
`setText` lisent aussi `param->name` d'une commande périmée.
Correction : stocker l'identifiant (ou l'index) du paramètre et le filtre (pointeur partagé), et
retrouver le `Parameter` à l'exécution de undo/redo ; ou faire que `setCustomParams` mette à jour
sur place.

Correction faite (`glcustom.cpp`, `filter.cpp`) : les paramètres qu'un nouveau texte de shader retire de
l'effet ne sont plus détruits, ils vont dans `retired` (détruits avec l'effet) et reviennent, le même
objet, quand le texte a de nouveau ce paramètre (même id et même type) ; ce que l'historique garde existe
donc toujours. Test `TestEffects::customParametersOutliveTheTextOfTheShader`.

Trouvé en la corrigeant : dupliquer un clip (ou couper un clip, `Scene::duplicateClip` et
`sceneSplitClip`) qui porte un effet Custom avec des paramètres plantait (signal 11) : le texte du shader
était pris dans `getParameters().last()`, qui est le dernier paramètre du texte et non l'éditeur, et les
valeurs étaient copiées par rang vers un effet qui n'avait pas encore les paramètres. Le texte est
maintenant lu dans l'éditeur (`GLCustom::shaderText()`) et posé avant la copie des valeurs. Test
`TestEditing::customEffectWithParametersSurvivesDuplicateAndSplit` (signal 11 sans la correction).

### G5. Export qui plante après un aperçu en retard — plausible, CORRIGÉ
`core/engine/composer.cpp:92` (`discardFrame`), `518-524` et `541-565` (`skipFrame`),
`core/engine/metronom.cpp:406`.
`skipFrame` est un `int` écrit par trois threads. `discardFrame` est un slot en file (thread GUI).
Aperçu en retard → `Metronom::runShow` émet `discardFrame(1)` à chaque image en retard ; pause ;
`Composer::play(false)` tourne dans le thread GUI, donc les événements `discardFrame` sont livrés
après la remise à 0 par le compositeur : `skipFrame = N > 0` reste. Un export lance un simple
RENDERPLAY : les N premières images sont composées en `Frame::NONE`, sans FBO, et
`Metronom::runRender` fait `f->fbo()->texture()` sur NULL. Le même compte périmé fait qu'un pas
ou une recherche ultérieure envoie une image NONE au viewer (`runOneShot` ne teste pas le type).
Correction : remettre `skipFrame` à 0 au démarrage de RENDERPLAY, ignorer `discardFrame` hors lecture
ou en mode export, rendre `skipFrame` atomique, et faire que `runRender` libère les frames non GLTEXTURE.

Correction faite (`composer.cpp`, `composer.h`, `metronom.cpp`) : `skipFrame` est un `std::atomic<int>` ;
`discardFrame` ne compte une image en retard que si le rattrapage est permis (`skipAllowed()` : lecture
montrée, ni pas, ni recherche, ni export), si bien qu'un événement qui arrive après l'arrêt ou pendant un
export ne laisse aucun compte ; `renderVideoFrame` ne saute des images que dans ce cas ; et
`Metronom::runRender` laisse de côté une image sans FBO au lieu de la lire. Test
`TestPlayback::latePicturesToldTooLateAreNotCounted`.


### G6. Déplacement vertical d'un clip sans commande d'annulation — vérifié, CORRIGÉ
`app/timeline/timeline.cpp:1013-1017` (avec `core/engine/scene.cpp:778-808`).
`clipItemMoved()` conclut « rien ne s'est passé » avec `oldPos == c->position()`, sans regarder la
piste. `Scene::move()` ne sort tôt que si position ET piste sont inchangées : un déplacement
purement vertical est appliqué au modèle, mais sans `UndoClipMove`, sans `updateAfterEdit()` et sans
rafraîchissement. Un undo ultérieur (commandes qui portent la piste 0) remet le clip dans la piste 0
sans le retirer de la piste 1 : il est dans deux pistes, ou la transition d'un mauvais voisin est retirée.
Scénario : Ctrl+glisser (le calage de 12 px est contourné) un clip tout droit vers la piste du dessous.
Correction faite : `if (oldPos == c->position() && oldTrack == newTrack) { ...; return; }`, sinon la
commande est empilée. Test : `TestEditing::moveToAnotherTrackAtTheSameTime` (le helper `drag` accepte
maintenant une piste d'arrivée).

---

## Moyens

### M-Engine-2. Le constructeur par copie de `Transition` partage les filtres — vérifié, CORRIGÉ
`core/engine/transition.cpp:24-31`, utilisé par `scene.cpp:187` (`duplicateClip`) et
`Sampler::addTimeline` (`sampler.cpp:167`). Les `QSharedPointer` du filtre vidéo et audio sont
partagés : dupliquer une timeline ou un clip qui porte une transition lie la copie à l'original
(déplacer un clip décale la transition de l'autre ; courbe, couleur, direction modifiées des deux
côtés). Correction : cloner les filtres comme `duplicateClip` le fait pour les effets
(`FilterCollection` + `duplicateFilter`) ; ne garder le partage que là où `sceneSplitClip` en a besoin.
Les `new Transition(t)` de `timeline.cpp` (annulations) en dépendent : à revoir ensemble.

Correction faite (`transition.cpp`, `scene.cpp`, `filter.cpp`) : `Transition::clone()` fait une copie à elle,
avec des filtres à elle (créés par `FilterCollection`, valeurs et clés copiées) ; `duplicateClip` s'en sert
(donc aussi la duplication d'une timeline). Le constructeur par copie garde le partage, que l'historique
des modifications demande (ce qu'il annule ou refait se fait sur ces filtres). `duplicateFilter` ajoutait les
clés d'animation à celles que le nouvel effet a déjà par défaut (clés doublées) : il les remplace. Test
`TestEditing::aCopyOfATransitionIsNotTheOriginal`.

### M-Engine-3. Fuite de frames dans la vignette — vérifié, CORRIGÉ
`core/engine/thumbnailer.cpp:238-243`. La boucle de repli
`for (...) f = input->getVideoFrame();` écrase `f` (≈ 26 fois) sans libérer ; chaque `Frame` garde un
tampon plein format dans le pool. Correction : `delete f` avant de réaffecter.

Correction faite (`thumbnailer.cpp`) : chaque image passée de la boucle est libérée, la dernière image reçue est
gardée (une réponse vide ne l'efface plus). `getSourceThumb()` prend l'image et la libère elle-même : une première
version de cette correction la libérait aussi après l'appel (double libération, plantage dans `makeThumb`, corrigé).

### M-Engine-4. `Composer::isPlaying()` : `lastMsg` masqué — vérifié, CORRIGÉ
`core/engine/composer.h:139` et `composer.cpp:99-102`, `222`. La variable locale `lastMsg` de
`run()` masque le membre ; le membre n'est jamais écrit, donc `isPlaying()` ne renvoie que `playing`,
qui n'est vrai qu'une fois RENDERSETPLAYBACKBUFFER traité. Après `Sampler::play(true, autreSens)`,
un `wheelSeek` immédiat ne stoppe pas le compositeur et RENDERFRAMEBYFRAME s'exécute pendant que le
Metronom tourne ; `videoFrames.isEmpty()` est lu sans verrou et `dequeue()` peut renvoyer NULL
(`composer.cpp:277-286`). Correction : utiliser le membre (ou un drapeau « démarrage demandé ») ;
tester le résultat de `dequeue()` au lieu de `isEmpty()`.

Correction faite (`composer.cpp`, `composer.h`) : le membre inutile est remplacé par `msgNow`, copie atomique du
message en cours de `run()` ; `isPlaying()` répond vrai dès que la lecture est demandée (message en file ou en
cours), sans prendre pour une lecture un saut ou une recherche ; `RENDERFRAMEBYFRAME` teste le résultat de
`dequeue()`. Test `TestPlayback::playingAskedIsPlaying`.

### M-Engine-5. `Scene::changed(begin, end)` écrase `update` — vérifié, CORRIGÉ
`core/engine/scene.cpp:1102-1106` : `p->update = (test de plage)` peut effacer un `update = true`
posé par `drain()`, `removeClip` ou `addClip` et pas encore consommé ; les index par piste restent
périmés. Correction : `|=`.

Correction faite (`scene.cpp`) : `p->update = p->update || …`. Test
`TestTimeline::aFarChangeDoesNotCancelANearOne`.

### M-Engine-6. Image dupliquée : profil périmé après RENDERUPDATE — confirmé (code), CORRIGÉ
`core/engine/composer.cpp:311-326` et `937-941`. `dst` vient de `freeVideoFrames`, et
`movitRender(update=true)` ne fait pas `setVideoFrame` : `dst->profile` est celui de l'ancien
usage de la frame (ou 25 ips / 1280x720 par défaut) ; cette frame devient `lastFrame` et fournit la
durée d'image à `RENDERSKIPBY` (`composer.cpp:299`), `Sampler::seekAfterShownFrame` (`sampler.cpp:509`)
et `fromComposerSetPlaybackBuffer` (`sampler.cpp:618`). Un projet à 30 ips : après une modification
d'effet en pause, un saut de N images tombe hors de la grille d'images. Correction :
`dst->profile = f->profile` ou appeler `setVideoFrame`.

Correction faite (`composer.cpp`) : `RENDERUPDATE` copie le profil de l'image remplacée (`dst->setVideoFrame( f )`).
Test `TestPlayback::redrawnPictureHasTheProfileOfTheProject` (change la cadence du projet après coup, redessine
une image : échoue sans la correction).

### M-Engine-7. Verrous manquants — plausible, CORRIGÉ
- `Scene::addTrack` / `removeTrack` (`scene.cpp:1333-1355`), `Scene::setProfile` (`scene.cpp:78`),
  `Sampler::loadPreview` (`sampler.cpp:403`, `413`) ne prennent pas `scene->mutex` alors que le
  compositeur lit pistes, clips et profil sous ce verrou. Copie d'un `Profile` (QString) en
  concurrence → crash possible ; `delete tracks.takeAt(i)` pendant que le compositeur tient le `Track*`.
- `StabilizeCollection` (`stabilizecollection.cpp:197`, `getRaw`, `glstabilize.cpp:23-46`) : listes
  sans verrou, `refcount` entier simple, `releaseRaw` appelé depuis `~GLStabilize`, donc depuis le
  thread qui lâche la dernière référence (peut être le compositeur) ; `checkStabTimer.stop()` appelé
  hors du thread propriétaire du timer.

Correction faite : `Scene::mutex` est récursif (les modifications qui s'appellent, comme le changement de
profil qui déplace les clips, le reprennent) ; `setProfile`, `addTrack` et `removeTrack` le prennent, et
`loadPreview` en profite par eux. `StabilizeCollection` a un verrou récursif sur ses listes et ses comptes
(`getRaw`, `releaseRaw`, `checkDetectionThreads`, `hasRunningJobs`) ; son minuteur est démarré par un appel en
file, au lieu d'être touché depuis un autre thread, et `~GLStabilize` ne l'arrête plus (il s'arrête avec son
objet) : seul `filterRemoved()`, appelé de l'interface, le fait. Tests
`TestEditing::tracksComeAndGoUnderTheLockOfTheScene` (plante 3 fois sur 3 sans le verrou) et
`aNewFrameRateMovesTheClips` (une attente du verrou sur lui-même bloquerait).

### M-Input-1. Audio : un seul `receive_frame` par paquet, EAGAIN = paquet jeté — plausible, CORRIGÉ (non reproduit)
`core/input/ffdecoder.cpp:826-834`. En FFmpeg 6, `send_packet` renvoie EAGAIN tant qu'un paquet
précédent n'est pas vidé ; le code jette alors le paquet et ne rappelle jamais `receive_frame` :
le son du clip peut devenir muet jusqu'à la fin. (PCM, AAC, MP3 donnent normalement une frame par
paquet ; codecs concernés non identifiés.) Correction : boucler sur `receive_frame` jusqu'à EAGAIN/EOF ;
sur EAGAIN du `send`, appeler `receive_frame` puis réessayer le même paquet. Même vérification pour la
vidéo (`ffdecoder.cpp:551-557`).

Correction faite (`ffdecoder.cpp`, audio et vidéo) : le décodeur est interrogé en premier (`receive_frame`), avant de
lui donner un paquet, si bien que les images qu'un paquet a données en plus sont reçues, et qu'un paquet
refusé avec EAGAIN n'est plus jeté : en vidéo il est remis en tête de la file et renvoyé une fois les images reçues,
en audio il reste le paquet courant (quatre refus de suite le font jeter, pour ne pas tourner à vide). Pas de
test dédié : aucun fichier connu ne donne plusieurs trames par paquet ; les suites de décodage, de formats, de
sortie et du son passent.

### M-Input-2. `haveAudio` / `haveVideo` non initialisés, lecture arrière d'un fichier introuvable, CORRIGÉ
`core/input/ffdecoder.cpp:15-30`, `272-285` ; `core/input/input_ff.cpp:93-120`, `229-232`, `587-599`.
Après un `ffOpen()` raté, les deux booléens sont aléatoires ou périmés ; la branche arrière de
`seekTo` ne positionne pas `eofVideo`/`eofAudio` en cas d'échec. Fichier déplacé + lecture arrière :
`getVideoFrame()` peut boucler à jamais dans `while (reorderedVideoFrames.queueEmpty()) usleep(1000)`,
semaphore tenu, compositeur bloqué. Correction : initialiser `haveAudio`, `haveVideo`, `doYadif` dans
le constructeur et en tête de `ffOpen()` ; positionner `eofVideo`/`eofAudio` dans `run()` si
`!decoder->formatCtx` et dans la branche arrière de `seekTo`.

Correction faite (`ffdecoder.cpp`, `input_ff.cpp`) : `haveAudio`, `haveVideo` et `doYadif` sont initialisés par le
constructeur, `ffOpen()` remet les flux et les deux booléens à zéro dès son début (un fichier qui ne s'ouvre pas ne
garde plus ce qu'avait le précédent), `run()` positionne `eofVideo` et `eofAudio` si le fichier a disparu, et la
branche arrière de `seekTo` le fait aussi quand rien ne vient. Tests `TestInputFF::decoderStartsWithNothing` et
`aFileWhichMovedIsReadBackwardWithoutWaiting` (celui-ci attend sans fin avec l'ancien code).

### M-Input-3. `getAudioFrame` en fin de flux : débordement de tampon possible, CORRIGÉ
`core/input/input_ff.cpp:619-631`. Après `readable(nSamples) == false`, le code teste `eofAudio` et
lit TOUS les échantillons en file avec `audioFrameList.read(f->data())`, alors que le tampon n'en
contient que `nSamples`. Le thread de décodage peut ajouter la dernière frame puis positionner
`eofAudio` entre les deux : débordement de tas (fenêtre étroite). Correction : retester
`readable(nSamples)` après `eofAudio`, borner la lecture à `nSamples`, rendre `eofAudio`/`eofVideo` atomiques.

Correction faite (`input_ff.cpp`, `input_ff.h`) : après `eofAudio`, `readable(nSamples)` est testé de nouveau
(les derniers échantillons ont pu arriver entre les deux tests), la lecture est bornée à `nSamples`
(`AudioFrameList::readUpTo`), et `eofVideo` / `eofAudio` sont atomiques. Test
`TestInputFF::lastReadOfASoundIsBounded`.

### M-VFX-1. `GLZoomIn::process()` ignore `el`, CORRIGÉ
`core/vfx/glzoomin.cpp:60-110`. Utilise des listes membres remplies par ses propres effets
(getMetronom) et non l'élément reçu : sortie de bornes ou crash si une chaîne est réutilisée pour
deux transitions identiques.

Correction faite (`glfilter.h`, `movitchain.h`, `composer.cpp`, `glzoomin.cpp`) : la chaîne est partagée par tous les
filtres qui ont sa description, et n'a pas été construite avec les effets de celui qui la traite. Le compositeur garde
dans `MovitFilter` les effets ajoutés pour chaque image de la transition (`first`, `second`) et les donne au
filtre (`useMovitEffects`) avant `process()` ; `GLZoomIn` s'en sert, et ne sort plus de ses listes si elles
sont vides. Test `TestEffects::zoomTransitionWithoutItsEffectsDoesNothing`.

### M-VFX-2. `GLSize` : descripteur et `process()` ne calculent pas le zoom de la même façon, CORRIGÉ
`core/vfx/glsize.cpp:46` contre `103-107`. Le descripteur (`resizeActive`) se fonde sur un zoom en
largeur, `process()` sur un zoom vertical dépendant du rapport d'aspect : une source plus haute que
le projet (16:10 dans du 16:9) n'a pas l'effet de redimensionnement ajouté.

Correction faite (`glsize.cpp`) : le descripteur calcule le zoom comme `process()` (par la hauteur pour une image plus
étroite que le projet). Test `TestEffects::resizeIsThereForAPictureTallerThanTheProject` (échoue sans la
correction).

### M-VFX-3. Sous-titres : longues répliques qui disparaissent, CORRIGÉ
`core/vfx/subtitles.cpp:94-103`. `indexAt()` ne remonte que de 4 entrées : une réplique longue
disparaît si 4 autres débutent pendant sa durée.

Correction faite (`subtitles.cpp`) : `indexAt()` remonte jusqu'à ce qu'une réplique ne puisse plus être affichée (une
heure avant l'instant), au lieu de 4 entrées. Test `TestTitles::longSubtitleStaysWhileOthersCome`.

### M-GUI-1. `pumpUiEvents` pendant le chargement, CORRIGÉ
`app/gui/projectfile.cpp:9-12`, `topwindow.cpp:2172-2204`. `processEvents(AllEvents)` pendant le
chargement permet de lancer Ouvrir ou Nouveau au milieu.

Correction faite (`projectfile.cpp`) : `pumpUiEvents()` (maintenant `ProjectFile::pumpUiEvents`) traite les événements
avec `ExcludeUserInputEvents` : la fenêtre se redessine, mais ce que fait l'utilisateur attend la fin du
chargement. Pas de test (Qt ne les écarte que pour les événements du système de fenêtres).

### M-GUI-2. Shader GLCustom sauvé seulement par son nom, CORRIGÉ
`app/gui/xmlizer.cpp:222-253`. S'il manque à la réouverture, le shader par défaut le remplace en silence.

Correction faite (`xmlizer.cpp`) : le texte du shader est aussi écrit dans le projet (`source`), et relu quand le
shader de ce nom n'est plus dans la collection ; seul un projet sans ce texte (ancien) retombe sur le shader par
défaut. Test `TestProject::customShaderIsKeptByTheProject` (échoue sans la correction).

### M-GUI-3. SAR hors plage écrit par la boîte de profil, CORRIGÉ
`projectprofiledialog` peut écrire un SAR hors de la plage 0,3 à 2 du chargeur (taille portrait sans
changement de ratio) : le projet ne peut plus être rouvert.

Correction faite (`projectprofiledialog.cpp`, `projectfile.h`) : un SAR hors de la plage que le chargeur accepte
(`MINPROJECTSAR`, `MAXPROJECTSAR`, maintenant partagés) devient 1, et la boîte l'indique en passant le ratio sur
« Size ». Test `TestProject::profileDialogKeepsAPixelShapeWhichLoads`.

### M-GUI-4. Fichiers sources manquants retirés sans marquer le projet modifié, CORRIGÉ
Les clips sont silencieusement ignorés au chargement ; un Ctrl+S ensuite les efface définitivement.

Correction faite (`topwindow.cpp`) : un projet chargé dont des clips ont été écartés (sources absentes ou erreur de
lecture) est marqué modifié (fermer demande d'enregistrer, le titre le montre), et le message dit qu'enregistrer les
oublie. Test `TestTimelines::aProjectWithMissingFilesIsMarkedChanged` (échoue sans la correction).

### M-Anim-1. Clés marquées décalées par `createKeyAt`, CORRIGÉ
`app/animation/animitem.cpp:158-176` (`createKeyAt`), `131-153` (`keyAtCursor`), appelants `1013`
(`keyValueChanged`), `940` et `975` (`ovdUpdate`). `createKeyAt()` insère une clé sans décaler
`marked` (indices) : les halos sont sur les anciennes clés, mais copier, supprimer, couper, déplacer
en groupe et les boutons d'interpolation agissent sur les indices de `marked`, donc sur d'autres clés.
Scénario : marquer les clés 2 et 3 (Ctrl+clic), taper une valeur sur une image sans clé : insertion à
l'index 1. Correction : décaler `marked` (indices ≥ pos, +1) puis `setMarks()`, ou `clearMarks()`.

Correction faite (`animitem.cpp`) : `createKeyAt()` décale les indices de `marked` (≥ position, +1) avec `setMarks()`.
Test `TestInterface::newKeyKeepsTheMarksOnTheirKeys` (échoue sans la correction).

---

## Mineurs

**Tous traités** (corrections et tests dans le commit « minor points of the review »). Ce qui reste tel quel : le seuil de
100 ms de la dérive audio (en dessous, rien n'est corrigé ; seule la branche qui jette des échantillons est
corrigée). Détail :

- **Fuites** : `exif_data_unref`, l'`AudioFrame` de `probe()`, les images de `runRender` rendues quand la lecture du PBO
  échoue, `addSelectionToTimeline` (clip qui ne tient pas : libéré, et dit), la copie de `Transition` du changement de
  vitesse, la vue de transition d'un clip supprimé (et celle du clip suivant, que la recherche par la place ne
  trouve pas très dézoomé), `wait()` dans `~InputImage` et `~OutputFF`.
- **Concurrence** : `initFFmpeg()` sous verrou et `initDone` positionné à la fin, `Spectrum::window()` initialisé
  par un statique, `InputFF::setProfile` différé quand le thread tourne (appliqué par `osp()` une fois arrêté).
- **Décodage et son** : `swr_init` vérifié et rééchelonneur refait aussi pour un changement de format ou de fréquence,
  décodeur vidé en fin de flux et reste du rééchelonneur daté, échantillons jetés par le début, image RGB888
  copiée ligne par ligne (`InputImage::setImage`), `sourceName` de `InputGLSL` laissé intact, `MemChunk` en entiers
  et chunk dédié pour une demande de plus de 128 tranches.
- **Interface** : `lastImage()` et `ovdPoints`, nom de sortie (`RenderingDialog::withoutExtension`) et plage vide,
  la boîte de profil du projet garde cadence et pixels qu'aucun préréglage n'a, celle de la source a toujours
  ce que dit le fichier parmi ses choix, « Propriétés » agit sur la source cliquée, clé de cache des titres, texte
  vide des effets de texte, noms réservés de `//PARAM`.
- **Animation et timeline** : garde `lo <= hi` de `itemMove`, fin du glisser quand la clé tenue disparaît
  (`forgetDrag`), conversions pixel/temps de la timeline avec le zoom montré (`currentZoom`) et non la cible.

### Fuites et durée de vie
- `core/input/input_image.cpp:64-80` : `exif_data_new_from_file()` jamais libéré (`exif_data_unref`).
- `core/input/ffdecoder.cpp:174-178` : `AudioFrame` de `probe()` fuit si `decodeAudio` échoue.
- `core/engine/metronom.cpp:429-445`, `464-481` (`runRender`) : si `glMapBuffer` renvoie NULL ou
  `av_malloc` échoue, `pendingFrame` est perdue (fuite de la frame et de son FBO, `freeVideoFrames`
  diminue ; après une dizaine d'échecs, le compositeur n'a plus de frame libre : export bloqué).
- `app/timeline/timeline.cpp:1647-1666` : `addSelectionToTimeline` ne supprime pas le clip courant
  quand `canMove` échoue (échec silencieux de surcroît).
- `app/timeline/timeline.cpp:708-720` : changement de vitesse, `new Transition(tail)` jamais supprimé
  (et à cause du partage des filtres, une référence de filtre fuit).
- `~ClipViewItem` ne supprime pas sa vue de transition (code commenté) : barre verte orpheline avec un
  zoom très éloigné (`timeline.cpp:839-869` avec `clipviewitem.cpp:106-111`).
- `~InputImage` et `~OutputFF` (`input_image.cpp:29-35`, `output_ff.cpp:34-37`) ne font pas de `wait()` :
  un `QThread` détruit en cours d'exécution est un `qFatal` ; `~InputImage` supprime aussi le sémaphore utilisé.

### Concurrence
- `core/output/common_ff.cpp:21-24` : `initFFmpeg()` met `initDone = true` avant de remplir les listes de
  codecs, depuis plusieurs threads (`std::call_once` ou verrou). Idem, bénin : `Spectrum::window()`.
- `Sampler::getInput()` réutilise des entrées sans arrêter leur thread ; `setProfile` écrit `outProfile`
  (QString) pendant que l'ancien thread de décodage tourne (`input_ff.h:229-233`, `sampler.cpp:785-842`).
  Arrêter le thread dans `setProfile` ou déplacer le travail dans `osp()` après `play(false)`.

### Décodage et son
- `swr_init()` non vérifié ; `swr` reconstruit seulement quand le nombre de canaux change, pas pour un
  changement de format ou de fréquence (`ffdecoder.cpp:338-360`, `856-861`).
- Queue de `swr` en fin de fichier écrite avec `writeDone(0, ...)` donc `bufPts = 0` : la dérive la jette ;
  le décodeur audio n'est jamais vidé (paquet NULL) en fin de flux (`ffdecoder.cpp:815-820` avec
  `input_ff.cpp:300-306`). Impact d'environ 1 ms.
- Dérive audio (`input_ff.cpp:286-306`) : seuil de 100 ms (un décalage audio/vidéo inférieur n'est jamais
  corrigé) ; la branche « dropping samples » raccourcit la frame par la fin au lieu du début et n'avance
  ni `bufOffset` ni `bufPts`.
- `core/input/input_image.cpp:107-120`, `168` : image `Format_RGB888` copiée avec le remplissage de ligne
  sur 4 octets, déclarée `Frame::RGB` compactée : image décalée ligne par ligne si la largeur n'est pas un
  multiple de 4. Convertir en RGBA8888/RGB32 ou copier ligne par ligne.
- `core/input/input_glsl.cpp:75` : `sourceName.replace("GLSL_", "")` modifie le membre ; travailler sur une copie.
- `core/engine/bufferpool.h:71-75` : `MemChunk::getBuffer` calcule le nombre de tranches en `float` (erreur
  d'arrondi au-delà de 16 Mio) ; une demande de plus de 128 tranches ne tient jamais (`Frame::data()` NULL).
  Division entière avec arrondi supérieur ; chunk dédié ou échec propre.

### Interface
- `core/videoout/videowidget.cpp:322-332`, `507-522` : `lastImage()` déréférence `fbo()` sans test ;
  le test SCALE de `mouseMoveEvent` lit `ovdPoints[0..3]` sans vérifier `count() >= 4`.
- `app/gui/renderingdialog.cpp` : le nom de sortie perd ce qui suit le dernier point (« clip_v1.2 » donne
  « clip_v1.mp4 ») et le test d'écrasement porte sur le nom abîmé ; pas de garde pour une plage vide
  (`encodeLength <= 0`, ETA infinie ou NaN).
- La boîte de profil change silencieusement les fps et SAR inhabituels en préréglages à l'OK ; ses
  listes de couleurs annoncent à tort des substitutions.
- `projectclipspage` : « Propriétés de la source » agit sur `currentItem` et non sur l'élément du clic droit
  en sélection multiple.
- `core/vfx/gltitle.cpp:149-153` : la clé de cache ignore `inDuration`/`outDuration`/`length` pour le
  style CENTERED (l'état renvoie le temps).
- `gltext.h`/`glvideotext.cpp` : `setText` avec un texte vide laisse `currentImage` NULL → déréférencement
  dans `set_gl_state`.
- `core/vfx/glcustom.cpp` : `//PARAM:editor:` entre en collision avec un identifiant de paramètre réservé.

### Animation et timeline
- `app/animation/animitem.cpp:1321-1330` (`itemMove`) : le calage `newX = qMax(lo, qMin(hi, snap))` n'a pas
  de garde `lo <= hi` (contrairement à `mouseDoubleClickEvent`, ligne 1371). Avec des clés plus proches que
  2 px, l'ordre des clés se casse (x non trié, `valueAt()` et `paintGraph` se trompent, x croisés ou
  dupliqués enregistrés). Si `lo > hi`, ne pas déplacer en temps ; même garde pour les clés synchronisées.
- `app/animation/animitem.cpp:791-807`, `813-864`, `101` (`keyDragStarted`, `eventFilter`, `setCursorPos`) :
  `draggedKey`/`draggingKey` ne sont remis à zéro que dans `keyReleased()`. Si la clé tenue est supprimée
  (Suppr, Ctrl+X) ou reconstruite (Ctrl+Z → `buildKeys`) pendant le glisser, `draggingKey` reste vrai
  (le curseur de l'éditeur se fige) et `draggedKey` pend (déréférencé à l'appui suivant sur Ctrl/Maj).
  Remettre à zéro dans `removeKey` et `buildKeys`.
- `app/timeline/timeline.cpp:377-383`, `443-459`, `2109-2114`, `1636-1638` et d'autres : pendant les
  250 ms d'animation du zoom, les conversions pixel → temps utilisent le zoom cible (`cursor->x() * zoom`)
  alors que items et curseur sont en unités de `currentZoom` (`playheadTime()` est correct). Découpage ou
  ajout lancé juste après un zoom : temps décalé du rapport `currentZoom/zoom`. Terminer l'animation
  (`setCurrentZoom(zoom)`) avant une édition, ou utiliser `shownZoom()`.

---

## Contrôlé et jugé sain

- Boucle `send_frame`/`receive_packet` et vidage de l'encodeur de sortie ; vidage par paquet NULL du
  décodage vidéo ; files Yadif ; tailles de `copyYUVPlanar` (impairs, 10 et 12 bits) ; verrous du callback
  SDL ; `AudioFrameList` ; tous les filtres `afx` (pas d'écriture hors bornes ni d'état non initialisé).
- Planification et exécution de `addTransitions()` ; calculs de ripple, trim et roll avec
  `Scene::rippleLimit`, `canTrim`, `rollLimit` ; propriété mémoire de `UndoClipSplit`, `UndoClipAdd`,
  `UndoClipRemove` ; collage et déplacement groupé des clés.

## Non lus

`core/engine/source.h`, `filter.h`, `parameter.h`, `filtercollection.h`, `cut.h/.cpp`, `util.h` ;
`core/input/input_timeline.h`, `input_glsl.h`, `core/output/common_ff.h`, `core/videoout/videowidget.h` ;
`app/timeline/trackmargin.cpp`, `selectwindowitem.*`, `timelinegraphicsview.h` et quelques petits en-têtes ;
`topwindow.cpp` au-delà des extraits sur les pistes et la restauration des animations. Le côté GUI qui
modifie les `Filter`/`Parameter` et son absence éventuelle de verrou contre les lectures du thread
compositeur (`getParamValue`, `AnimationGraph::valueAt`) n'a pas été vérifié. `vidstab` est exclu.

## Décisions (hors défauts)

Toutes prises.

- **Loi par défaut du fondu audio pour les anciens projets** : puissance constante, aussi pour les anciens
  projets (décidé par le propriétaire du projet : un projet sans ce réglage prend le défaut au chargement).
  `AudioCrossFade`, test `TestAudio::crossfadeLaws`.
- **`WheelGuard`** : la molette ne modifie plus aucune valeur dans les panneaux d'effets, même sur un champ qui
  a le focus ; elle fait défiler la page (décidé). Le reste de l'application (lecteur, zoom de la timeline,
  éditeur d'animation) n'est pas touché. Test `TestInterface::wheelDoesNotChangeTheSettingsOfAnEffect`.
- **Le son d'un export finissait quelques images trop tôt** : oui, le compositeur compose le son qui reste quand les
  images atteignent la fin de la scène, pour un export (`Composer::finishAudio`, appelé à `PROCESSEND` en mode
  rendu, en avant). Le son se compose à son rythme, avec les images libres qu'il trouve, et pouvait avoir du
  retard. Test `TestPlayback::soundIsFinishedWhenThePicturesEnd` (la fonction, pas l'export complet).
- **Nits de `addTransitions`** : le pas d'annulation n'est ouvert qu'au premier changement (aucun pas vide
  quand ce qui est demandé est déjà ainsi), le compte « made » ne compte que ce qui est fait ou changé, et un
  message dit « La transition est déjà comme demandé » au lieu d'un échec. Test
  `TestEditing::addTransitionAlreadyAsAskedChangesNothing`.
