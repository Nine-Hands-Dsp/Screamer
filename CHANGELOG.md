# Changelog Screamer

## 1.8.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 1.8.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 1.7.0 (25 déc. 2026)
- Presets dans un dossier : Load User Preset, Save User Preset et Preset Folder (clic sur la barre de presets ou clic droit) enregistrent et chargent autant de presets que voulu dans le dossier choisi, sous-dossiers compris. Un dossier par pédale, ou un seul pour toutes les pédales.
- Les anciens presets User 1 à 9 sont repris automatiquement dans ce dossier.
- Barre de presets : les flèches ◀ ▶ restent toujours affichées, même pendant un réglage, et parcourent les presets d'usine puis ceux du dossier.
- Le menu des presets s'ouvre centré sur la barre.
- L'écran des presets n'est plus jamais vide : le nom du preset reste affiché, suivi de « * » dès qu'un réglage a changé.
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Menus communs avec une majuscule à chaque mot.

## 1.6.2 (25 déc. 2026)
- Entrée plus douce sur les signaux très forts (au-delà d'environ −12 dBFS) : la pédale comprime davantage les grosses attaques, jusqu'à environ 3 dB de moins sur les crêtes avec un signal à 0 dBFS. Le son reste identique à niveau de jeu normal.

## 1.6.1 (24 déc. 2026)
- Saturation un peu plus douce à niveau égal, sur toute la course de DRIVE.
- TONE : nouvelle course, plus de présence vers 20-25 %, plus sombre au milieu, l'aigu s'ouvre au-delà de 60 % ; un peu moins de grave autour de 100 Hz.
- Sortie environ 0,3 dB plus forte à réglage égal.
- Les potards répondent encore plus vite (environ 1 ms).

## 1.6.0 (24 déc. 2026)
- Son revu sur toute la course des potards : saturation plus douce au repos et qui monte plus tôt avec DRIVE, grave plus plein sous 200 Hz, aigu un peu plus sombre.
- TONE : nouvelle course, presque sans effet sur le premier dixième, l'essentiel du réglage entre 25 et 75 %.
- LEVEL : volume proportionnel à la position (midi = 6 dB sous le maximum) ; à midi, la pédale sort environ 2 dB plus fort qu’avant ; au maximum, environ 8 dB moins fort qu’avant.
- Les potards répondent plus vite (environ 2 ms au lieu de 14).

## 1.5.1 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

