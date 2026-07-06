# RobustButton

*[English version](README.md)*

Gestion robuste des boutons poussoirs en **environnement électriquement perturbé** —
là où l'anti-rebond classique ne suffit pas.

## Le problème dont personne ne parle

Tous les tutoriels Arduino traitent le **rebond mécanique** : quand on appuie sur un
bouton, les contacts métalliques rebondissent quelques millisecondes et produisent une
salve de fronts. Un petit condensateur RC lisse tout ça. Fin de l'histoire.

Mais il existe un second problème, très différent, que la plupart des tutoriels
ignorent : la **fausse détection par perturbation électromagnétique**. Le bouton n'est
*pas touché*, et pourtant l'entrée se déclenche — parce qu'une impulsion transitoire
(commutation d'un relais ou d'un contacteur, démarrage d'un moteur, basculement tarifaire
d'un compteur électrique) a couplé un faux front sur la ligne.

Cette librairie est née d'un cas réel : un gestionnaire de chauffage qui recevait de
fausses commandes **chaque jour à la même heure**, précisément au moment où le compteur
Linky basculait de période tarifaire. Personne n'avait rien touché. Le transitoire de
commutation suffisait à déclencher l'interruption.

## Pourquoi un condensateur RC ne suffit pas

Un condensateur RC d'anti-rebond **lisse** le signal — mais il ne **distingue pas** un
vrai appui d'une perturbation. Il ralentit le transitoire, il ne l'identifie pas. Une
impulsion EMI assez énergique passe au travers et arrive au GPIO sous forme de front
propre.

Pire : un condensateur trop gros **ralentit aussi le front réel**, ce qui peut faire
déclencher plusieurs fois une interruption sur front le long de la pente. Il faut alors
un trigger de Schmitt pour re-raidir le front. C'est un arbitrage, rarement expliqué.

## Ce que fait cette librairie : la discrimination temporelle

Le RC pose la question *« ce signal est-il rapide ? »*. Cette librairie pose une question
différente : **« ce niveau persiste-t-il ? »**

Un vrai appui **dure** — le doigt reste posé des dizaines de millisecondes. Un
transitoire EMI est **fugace** — de quelques µs à quelques ms. En exigeant que le niveau
actif soit toujours présent **après un délai de confirmation**, on rejette par nature
tout transitoire, quelle que soit son énergie.

Le pattern, non bloquant, est le suivant :

1. **L'ISR ne fait rien d'autre que poser un flag et un timestamp.** Aucun traitement,
   aucun accès I2C, aucune liaison série, aucune logique dans l'interruption. C'est la
   règle d'or.
2. **`update()`, appelée dans `loop()`, attend le délai de confirmation puis relit le
   pin.** Niveau toujours actif → vrai appui. Niveau disparu → transitoire, ignoré
   (et compté).

## Défense en profondeur : le matériel *et* le logiciel

Les deux approches sont complémentaires, chacune à sa place :

- **Le matériel (RC + éventuel trigger de Schmitt)** absorbe le rebond mécanique et
  écrête les transitoires les plus violents avant le GPIO. Il protège aussi l'entrée
  physiquement.
- **Le logiciel (confirmation différée)** tranche sur la persistance : il rejette tout
  ce qui ne dure pas autant qu'un vrai appui — y compris les parasites qui auraient
  franchi le RC.

Ni l'un ni l'autre seul n'est optimal. Le RC seul laisse passer les EMI énergiques. Le
logiciel seul fonctionne (cette librairie le prouve), mais un RC matériel lui facilite
la tâche et ajoute une protection physique. En milieu sévère, on utilise les deux.

## Utilisation

```cpp
#include <RobustButton.h>

RobustButton button(7);          // bouton entre le GPIO 7 et GND (active-bas)

void setup() {
  button.begin();                // interruption + confirmation différée
}

void loop() {
  if (button.update()) {         // true une fois, à la confirmation d'un appui
    // traiter l'appui
  }
}
```

### Réglages pour environnement perturbé

```cpp
button.setConfirmMs(40);         // durée minimale exigée d'un vrai appui
button.setDebounceMs(60);        // intervalle minimal entre deux appuis acceptés

// Diagnostiquer la perturbation : si ce compteur grimpe à heure fixe,
// vous avez trouvé votre source EMI.
Serial.println(button.glitchCount());
```

## API

| Méthode | Description |
|---------|-------------|
| `RobustButton(pin, activeLow=true)` | Constructeur. `activeLow=true` : pull-up interne, bouton vers GND. |
| `begin(useInterrupt=true)` | Configure le pin et (optionnellement) l'interruption. `false` = polling pur. |
| `update()` | À appeler à chaque loop. Retourne `true` une fois à la confirmation d'un appui. Non bloquant. |
| `isPressed()` | Niveau brut courant (actif ou non). |
| `glitchCount()` | Nombre de transitoires rejetés depuis le démarrage (diagnostic). |
| `setConfirmMs(ms)` | Fenêtre de confirmation (défaut 30 ms). |
| `setDebounceMs(ms)` | Intervalle minimal entre deux appuis acceptés (défaut 50 ms). |

## Licence

MIT — Denis Mattera (Papy Makers)

---

*Le code et ses commentaires sont en anglais (`src/RobustButton.h`), convention du code
open-source. Une copie commentée en français est disponible pour référence dans
[`extras/RobustButton.fr.h`](extras/RobustButton.fr.h) — c'est de la documentation, elle
n'est pas compilée.*
