// =============================================================================
// NoisyEnvironment — Bouton en milieu électriquement perturbé
//
// Cas réel : un gestionnaire de chauffage dont l'entrée bouton captait de
// fausses commandes au moment du basculement tarifaire d'un compteur Linky
// (commutation qui couple une impulsion EMI sur la ligne, sans appui réel).
//
// RobustButton rejette ces transitoires par discrimination temporelle : un vrai
// appui persiste au-delà de la fenêtre de confirmation, un parasite non.
//
// Cet exemple :
//   - allonge un peu la fenêtre de confirmation (environnement bruité),
//   - affiche le compteur de parasites rejetés → utile pour DIAGNOSTIQUER la
//     sévérité des perturbations et corréler avec des événements externes
//     (heure d'un basculement tarifaire, démarrage d'un moteur, etc.).
// =============================================================================

#include <RobustButton.h>

constexpr uint8_t BUTTON_PIN = 7;

RobustButton button(BUTTON_PIN);

void setup() {
  Serial.begin(115200);

  button.begin();
  // Fenêtre de confirmation un peu plus longue : on exige que le niveau tienne
  // 40 ms avant d'accepter. Les transitoires EMI (µs à quelques ms) sont
  // largement filtrés, un appui humain (>100 ms) passe sans souci.
  button.setConfirmMs(40);
  button.setDebounceMs(60);

  Serial.println("RobustButton — environnement perturbe");
}

unsigned long lastReport = 0;

void loop() {
  if (button.update()) {
    Serial.println(">> Appui REEL confirme");
  }

  // Rapport périodique du nombre de parasites rejetés.
  // Si ce compteur grimpe à heure fixe, vous tenez la source EMI.
  if (millis() - lastReport >= 10000) {
    lastReport = millis();
    Serial.printf("Parasites rejetes depuis le boot : %lu\n",
                  button.glitchCount());
  }
}
