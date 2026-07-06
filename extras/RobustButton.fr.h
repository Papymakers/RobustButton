// =============================================================================
// RobustButton.fr.h — COPIE COMMENTÉE EN FRANÇAIS (documentation)
//
// ⚠️  Ce fichier n'est PAS compilé. Le code de référence est src/RobustButton.h
//     (commentaires en anglais). Cette copie existe uniquement pour les
//     lecteurs francophones qui veulent comprendre le fonctionnement dans leur
//     langue. En cas de divergence, src/RobustButton.h fait foi.
// =============================================================================

// =============================================================================
// RobustButton.h — Bouton poussoir robuste en environnement perturbé
//
// Traite DEUX problèmes distincts que la plupart des anti-rebonds ignorent :
//
//   1) Le REBOND MÉCANIQUE — les contacts rebondissent quelques ms à l'appui.
//   2) Les PARASITES ÉLECTROMAGNÉTIQUES — une impulsion transitoire (commutation
//      d'un relais, d'un contacteur, basculement tarifaire d'un compteur…) couple
//      un faux front sur la ligne alors que PERSONNE n'a appuyé.
//
// Un condensateur RC matériel lisse le rebond mécanique mais ne DISTINGUE pas un
// vrai appui d'un parasite : il ralentit le transitoire, il ne l'identifie pas.
//
// Ce filtre logiciel pose une question différente : « le niveau PERSISTE-t-il ? »
// Un vrai appui dure (des dizaines de ms, le doigt reste), un parasite est fugace.
// En exigeant que le niveau soit TOUJOURS présent après un délai de confirmation,
// on élimine par nature tout ce qui est transitoire, quelle que soit son énergie.
//
// Principe (discrimination temporelle, non bloquante) :
//   - L'ISR ne fait RIEN d'autre que poser un flag + un timestamp. Aucun
//     traitement, aucun accès I2C/série, aucune logique dans l'interruption.
//   - update(), appelée dans loop(), attend le délai de confirmation puis RELIT
//     l'état réel du pin. Niveau actif confirmé → vrai appui. Sinon → parasite
//     ignoré (avec compteur, utile pour diagnostiquer un environnement bruité).
//
// MIT License — Denis Mattera (Papy Makers)
// =============================================================================

#pragma once
#include <Arduino.h>

class RobustButton {
public:
  // activeLow = true  : bouton entre le pin et GND, pull-up interne (défaut)
  // activeLow = false : bouton entre le pin et VCC, pull-down externe requis
  RobustButton(uint8_t pin, bool activeLow = true)
    : _pin(pin), _activeLow(activeLow) {}

  // À appeler dans setup(). Configure le pin et attache l'interruption.
  // useInterrupt = false : mode 100 % polling (pas d'ISR), pour les pins sans
  //                        interruption ou si l'on préfère éviter les ISR.
  void begin(bool useInterrupt = true) {
    pinMode(_pin, _activeLow ? INPUT_PULLUP : INPUT);
    _lastLevel = _rawActive();
    _useInterrupt = useInterrupt;
    if (_useInterrupt) {
      attachInterruptArg(digitalPinToInterrupt(_pin),
                         _isrTrampoline, this,
                         _activeLow ? FALLING : RISING);
    }
  }

  // À appeler à chaque tour de loop(). Non bloquant.
  // Retourne true UNE fois, au moment où un appui est confirmé.
  bool update() {
    bool justPressed = false;
    const unsigned long now = millis();

    // Source d'un candidat : soit l'ISR a levé le flag, soit (mode polling)
    // on détecte un front actif par lecture directe.
    bool candidate = false;
    if (_useInterrupt) {
      noInterrupts();
      candidate = _isrFlag;
      _isrFlag  = false;
      interrupts();
    } else {
      bool level = _rawActive();
      if (level && !_lastLevel) candidate = true;
      _lastLevel = level;
    }

    // Nouveau candidat → on arme la fenêtre de confirmation
    if (candidate && !_pending) {
      _pending      = true;
      _pendingStart = now;
    }

    // Fenêtre de confirmation écoulée → on RELIT le pin
    if (_pending && (now - _pendingStart >= _confirmMs)) {
      _pending = false;
      if (_rawActive()) {
        // Niveau actif toujours présent → vrai appui
        if (now - _lastAcceptedMs >= _debounceMs) {
          _lastAcceptedMs = now;
          justPressed = true;
        }
      } else {
        // Le niveau a disparu → c'était un transitoire (parasite EMI)
        _glitchCount++;
      }
    }

    return justPressed;
  }

  // Lecture directe de l'état courant (niveau, filtré du rebond mécanique simple)
  bool isPressed() const { return _rawActive(); }

  // Nombre de parasites rejetés depuis le démarrage (diagnostic environnement)
  uint32_t glitchCount() const { return _glitchCount; }
  void     resetGlitchCount()  { _glitchCount = 0; }

  // Réglages (avant ou pendant l'exécution)
  void setConfirmMs(uint16_t ms)  { _confirmMs  = ms; }  // fenêtre de confirmation
  void setDebounceMs(uint16_t ms) { _debounceMs = ms; }  // anti-répétition

private:
  uint8_t  _pin;
  bool     _activeLow;
  bool     _useInterrupt   = true;

  volatile bool _isrFlag   = false;
  bool     _pending        = false;
  unsigned long _pendingStart   = 0;
  unsigned long _lastAcceptedMs = 0;
  bool     _lastLevel      = false;
  uint32_t _glitchCount    = 0;

  uint16_t _confirmMs      = 30;   // durée minimale d'un vrai appui (ms)
  uint16_t _debounceMs     = 50;   // intervalle mini entre deux appuis acceptés

  // Niveau "actif" en tenant compte de la logique active-bas / active-haut
  bool _rawActive() const {
    bool raw = digitalRead(_pin);
    return _activeLow ? (raw == LOW) : (raw == HIGH);
  }

  // Trampoline ISR : l'interruption ne fait QUE poser le flag + timestamp.
  // Aucune logique, aucun accès périphérique — c'est la règle d'or.
  static void IRAM_ATTR _isrTrampoline(void* arg) {
    RobustButton* self = static_cast<RobustButton*>(arg);
    self->_isrFlag = true;
  }
};
