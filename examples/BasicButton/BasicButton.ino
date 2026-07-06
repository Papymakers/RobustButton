// =============================================================================
// BasicButton — Utilisation minimale de RobustButton
//
// Un bouton entre le GPIO et GND (active-bas, pull-up interne).
// Affiche un message à chaque appui CONFIRMÉ.
// =============================================================================

#include <RobustButton.h>

constexpr uint8_t BUTTON_PIN = 7;

RobustButton button(BUTTON_PIN);   // active-bas par défaut

void setup() {
  Serial.begin(115200);
  button.begin();                  // interruption + confirmation différée
  Serial.println("RobustButton — exemple basique");
}

void loop() {
  if (button.update()) {
    Serial.println("Appui confirme !");
  }

  // ... le reste de votre programme, jamais bloqué par le bouton ...
}
