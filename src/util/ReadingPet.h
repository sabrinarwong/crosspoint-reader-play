#pragma once

#include <I18nKeys.h>

#include <cstdint>

namespace readingPet {

// Species values match CrossPointSettings::READING_PET so settings and pet
// lookup stay in lockstep as additional starters are added.
enum class PetSpecies : uint8_t {
  None = 0,
  Charmander = 1,
};

inline constexpr uint8_t SPECIES_COUNT = 1;  // excludes PetSpecies::None

enum class PetStage : uint8_t {
  Stage1 = 0,
  Stage2 = 1,
  Stage3 = 2,
};

enum class PetMood : uint8_t {
  Idle = 0,
  Cozy = 1,
  Sparked = 2,
  Evolved = 3,
};

struct PetProgress {
  uint32_t readingSeconds = 0;
  uint32_t pagesTurned = 0;
  uint16_t sessionsCompleted = 0;
  uint8_t lastSeenStage = 0;
};

struct PetStatus {
  PetSpecies species = PetSpecies::None;
  PetStage stage = PetStage::Stage1;
  PetMood mood = PetMood::Idle;
  uint8_t level = 5;
  uint8_t levelProgressPct = 0;
  StrId stageNameId = StrId::STR_PET_CHARMANDER;
  StrId phraseId = StrId::STR_PET_CHARMANDER_IDLE_1;
  const uint8_t* sprite = nullptr;
  uint8_t spriteWidth = 0;
  uint8_t spriteHeight = 0;
  bool newlyEvolved = false;
};

inline constexpr uint8_t START_LEVEL = 5;
inline constexpr uint8_t MAX_LEVEL = 100;
inline constexpr uint32_t POINTS_PER_LEVEL = 15;
inline constexpr uint8_t STAGE2_MIN_LEVEL = 16;
inline constexpr uint8_t STAGE3_MIN_LEVEL = 36;
inline constexpr int SPARKED_BOOK_PROGRESS_PCT = 80;
inline constexpr uint32_t MIN_SESSION_SECONDS = 10;
inline constexpr uint16_t MIN_SESSION_PAGES = 3;

PetSpecies speciesFromSetting(uint8_t settingValue);
uint32_t computePoints(uint32_t readingSeconds, uint32_t pagesTurned);
uint8_t computeLevel(uint32_t points);
uint8_t computeLevelProgressPct(uint32_t points);
PetStage computeStage(PetSpecies species, uint8_t level);

// Credits active reading time and forward page turns to persisted pet progress.
// Returns true when the flushed activity qualified as a completed reading session.
bool recordSession(PetProgress& progress, uint32_t activeSeconds, uint16_t pagesRead);

// RAM-only cross-screen handoff so ReaderActivity and HomeActivity do not keep
// transient pet flags in persisted CrossPointState or static locals.
void markSessionFinished();
bool consumeSessionFinished();
uint32_t nextPhraseIndex(const PetProgress& progress);

// Computes the active pet's sprite, level, evolution stage, mood, and phrase.
// Pure and allocation-free; caller owns persisting lastSeenStage when newlyEvolved is true.
PetStatus evaluate(PetSpecies species, const PetProgress& progress, bool hasOpenBook, int currentBookProgressPct,
                   bool justFinishedSession, uint32_t phraseIndex);

struct PetRect {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
};

enum class BadgeLayoutMode : uint8_t {
  Hidden = 0,
  Showcase = 1,
  SideBySide = 2,
  Compact = 3,
};

struct BadgeLayout {
  BadgeLayoutMode mode = BadgeLayoutMode::Hidden;
  int spriteScale = 1;
  PetRect badgeRect;
  PetRect spriteRect;
  PetRect bubbleRect;
  int tailAnchorX = 0;
  int tailAnchorY = 0;
  int tailTipX = 0;
  int tailTipY = 0;
  int captionX = 0;
  int captionY = 0;
  int xpBarX = 0;
  int xpBarY = 0;
  int xpBarWidth = 0;
};

inline constexpr int BUBBLE_PAD_X = 10;
inline constexpr int BUBBLE_PAD_Y = 4;
inline constexpr int SHOWCASE_BUBBLE_PAD_X = 10;
inline constexpr int SHOWCASE_BUBBLE_PAD_Y = 8;
inline constexpr int BUBBLE_RADIUS = 8;
inline constexpr int SHOWCASE_BUBBLE_RADIUS = 10;
inline constexpr int SHOWCASE_TAIL_HEIGHT = 10;
inline constexpr int SHOWCASE_TAIL_GAP = 14;
inline constexpr int SHOWCASE_CAPTION_GAP = 8;
inline constexpr int SHOWCASE_XP_GAP = 5;
inline constexpr int FULL_TAIL_GAP = 8;
inline constexpr int COMPACT_TAIL_GAP = 6;
inline constexpr int CAPTION_GAP = 3;
inline constexpr int MAX_BUBBLE_WIDTH = 264;
inline constexpr int MAX_SHOWCASE_BUBBLE_WIDTH = 216;
inline constexpr int MIN_BUBBLE_WIDTH = 96;
inline constexpr int XP_BAR_MIN_WIDTH = 24;
inline constexpr int XP_BAR_HEIGHT = 4;

// Maximum inner text width available inside the speech bubble (0 when too narrow).
int maxBubbleTextWidth(int availableWidth, int spriteWidth, int spriteScale, bool showcase = false);
int minShowcaseHeight(int spriteHeight, int spriteScale, int phraseLineHeight, int captionLineHeight, int bubbleLines);
int minScaledBadgeHeight(int spriteHeight, int spriteScale, int phraseLineHeight, int captionLineHeight,
                         int bubbleLines);
int minCompactBadgeHeight(int spriteHeight, int lineHeight);

// Pure geometry solvers for the Home Screen reading pet.
// Showcase centers bubble (with downward tail) -> large sprite -> bold caption + XP bar
// inside a dedicated right-half column beside the Home menu.
BadgeLayout computeShowcaseBadgeLayout(PetRect availableArea, int spriteWidth, int spriteHeight, int spriteScale,
                                       int phraseLineHeight, int captionLineHeight, int textWidth, int bubbleLines,
                                       int captionWidth);
BadgeLayout computeScaledBadgeLayout(PetRect availableArea, int spriteWidth, int spriteHeight, int spriteScale,
                                     int phraseLineHeight, int captionLineHeight, int textWidth, int bubbleLines,
                                     int captionWidth);
BadgeLayout computeCompactBadgeLayout(PetRect availableArea, int spriteWidth, int spriteHeight, int lineHeight,
                                      int textWidth);

}  // namespace readingPet
