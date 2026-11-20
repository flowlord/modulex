# Système de couleurs opposées

Objectif : qu’aucun texte d’OSAI ne se confonde avec le fond, sur le fond
d’écran lui-même comme sur les panneaux.

## Analyse du fond

Le fond est réduit à 960 × 540 puis échantillonné (cases de 2 × 2 pixels, au
plus 2 048 points par zone) dans les zones où OSAI dessine, calculées depuis le
QML pour 1280 × 720, 1920 × 1080 et 2560 × 1440 : liste du XMB, entrée
sélectionnée, rangée des catégories, nom de catégorie, barre d’état. Des
k-moyennes en OKLab donnent les couleurs dominantes et la teinte dominante.

## Proposition

1. **Polarité** : le texte (clair ou foncé) qui obtient le meilleur contraste sur
   la zone des entrées décide du thème clair ou sombre. En thème clair, OSAI
   affiche le fond en *Fit* : LIGT exporte un fond 16:9 exact.
2. **Teintes** : l’accent prend la teinte **opposée** à la teinte dominante du
   fond (ou complémentaire divisée, triadique, analogue, monochrome) ; surfaces
   et textes prennent une teinte légère accordée au fond.
3. **Clartés** : chaque jeton part d’une valeur « opposée » au fond puis est
   déplacé vers l’extrême par dichotomie, teinte et chroma conservées, jusqu’à
   satisfaire ses règles. Les valeurs sont arrondies à 8 bits avant contrôle.
4. **Voile de lisibilité** : si le texte le plus extrême ne suffit pas (fond
   chargé), une bande douce est assombrie (ou éclaircie) sous le XMB et la barre
   d’état, avec la quantité minimale nécessaire. Le même calcul
   (`scrim_weight`) sert au GPU et à l’analyse.
5. **Plaque de sélection** : voile clair discret si possible, sinon verre sombre
   protecteur ; jamais une plaque qu’OSAI rendrait translucide (`readablePlate`).
6. **Couleurs épinglées** : conservées ; avec « Garantir la lisibilité », seule
   leur clarté est corrigée au minimum, et la correction est signalée.

## Règles de contraste

Mesurées au 2e centile des points du fond (les points isolés ne bloquent pas),
avec l’opacité réelle du texte. Niveaux : AA (4,5:1 texte, 3:1 graphique) ou AAA
(7:1).

| Règle | Premier plan | Fond |
|---|---|---|
| Entrées du XMB | textPrimary à 72 % | fond d’écran (liste) |
| Entrée sélectionnée | textPrimary | plaque sur le fond |
| Description | textSecondary à 84 % | plaque sur le fond |
| Nom de catégorie | textPrimary | fond d’écran |
| Heure | textPrimary | dégradé de la barre d’état |
| Date, indicateurs | textDim | dégradé de la barre d’état |
| Réseau actif, batterie faible | accent, danger (3:1) | barre d’état |
| Icône Agent animée | accent (3:1) | rangée des catégories |
| Titres, messages, libellés | textPrimary / textSecondary / textDim | surface |
| Cartes de la galerie | textPrimary / textSecondary / textDim | surfaceAlt, plaque |
| Bouton sélectionné, confirmation | textPrimary, accent | plaque sur surface |
| Volume, bordures actives | accent (3:1) | surface |
| Numéros de la barre d’applications | accentText | accent |
| Notification urgente | danger | surface |
| Croix de fermeture survolée | accentText (3:1) | danger |
| Démarrage | textPrimary | backgroundBase |
| Liserés, sélection visible | hairline, plaque (décoratif) | surface |

Les pictogrammes des icônes reçoivent aussi une encre opposée : la couleur la
plus contrastée avec la plaque (au moins 3:1, WCAG 1.4.11), mesurée ensuite sur
l’icône rendue. La **carte de lisibilité** de l’aperçu colore chaque zone du
fond selon le contraste du texte principal.
