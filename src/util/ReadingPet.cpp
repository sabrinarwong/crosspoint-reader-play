#include "util/ReadingPet.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>

#include "images/ReadingPetSprites.h"

namespace readingPet {
namespace {

struct StageSpec {
  StrId nameId;
  StrId evolvedPhraseId;
  const uint8_t* sprite;
  uint8_t minLevel;
};

struct PhrasePool {
  const StrId* items;
  size_t count;
};

struct SpeciesSpec {
  PetSpecies species;
  std::array<StageSpec, 3> stages;
  PhrasePool idlePhrases;
  PhrasePool cozyPhrases;
  PhrasePool sparkedPhrases;
};

constexpr StrId CHARMANDER_IDLE_PHRASES[] = {
    StrId::STR_PET_CHARMANDER_IDLE_1,
    StrId::STR_PET_CHARMANDER_IDLE_2,
    StrId::STR_PET_CHARMANDER_IDLE_3,
};

constexpr StrId CHARMANDER_COZY_PHRASES[] = {
    StrId::STR_PET_CHARMANDER_COZY_1, StrId::STR_PET_CHARMANDER_COZY_2, StrId::STR_PET_CHARMANDER_COZY_3,
    StrId::STR_PET_CHARMANDER_COZY_4, StrId::STR_PET_CHARMANDER_COZY_5, StrId::STR_PET_CHARMANDER_COZY_6,
};

constexpr StrId CHARMANDER_SPARKED_PHRASES[] = {
    StrId::STR_PET_CHARMANDER_SPARKED_1,
    StrId::STR_PET_CHARMANDER_SPARKED_2,
    StrId::STR_PET_CHARMANDER_SPARKED_3,
    StrId::STR_PET_CHARMANDER_SPARKED_4,
};

constexpr SpeciesSpec SPECIES_TABLE[] = {
    {
        PetSpecies::Charmander,
        {{
            {StrId::STR_PET_CHARMANDER, StrId::STR_PET_CHARMANDER_IDLE_1, readingPetSprites::CHARMANDER, START_LEVEL},
            {StrId::STR_PET_CHARMELEON, StrId::STR_PET_CHARMANDER_EVOLVED_2, readingPetSprites::CHARMELEON,
             STAGE2_MIN_LEVEL},
            {StrId::STR_PET_CHARIZARD, StrId::STR_PET_CHARMANDER_EVOLVED_3, readingPetSprites::CHARIZARD,
             STAGE3_MIN_LEVEL},
        }},
        {CHARMANDER_IDLE_PHRASES, sizeof(CHARMANDER_IDLE_PHRASES) / sizeof(CHARMANDER_IDLE_PHRASES[0])},
        {CHARMANDER_COZY_PHRASES, sizeof(CHARMANDER_COZY_PHRASES) / sizeof(CHARMANDER_COZY_PHRASES[0])},
        {CHARMANDER_SPARKED_PHRASES, sizeof(CHARMANDER_SPARKED_PHRASES) / sizeof(CHARMANDER_SPARKED_PHRASES[0])},
    },
};

static_assert(sizeof(SPECIES_TABLE) / sizeof(SPECIES_TABLE[0]) == SPECIES_COUNT,
              "SPECIES_COUNT must match SPECIES_TABLE size");

std::atomic<bool> sessionFinishedFlag{false};
uint32_t phraseCounter = 0;
bool phraseCounterSeeded = false;

const SpeciesSpec* findSpecies(const PetSpecies species) {
  for (const auto& entry : SPECIES_TABLE) {
    if (entry.species == species) return &entry;
  }
  return nullptr;
}

StrId pickPhrase(const PhrasePool& pool, const uint32_t phraseIndex) {
  return pool.items[phraseIndex % pool.count];
}

}  // namespace

PetSpecies speciesFromSetting(const uint8_t settingValue) {
  for (const auto& entry : SPECIES_TABLE) {
    if (static_cast<uint8_t>(entry.species) == settingValue) return entry.species;
  }
  return PetSpecies::None;
}

uint32_t computePoints(const uint32_t readingSeconds, const uint32_t pagesTurned) {
  const uint32_t minutes = readingSeconds / 60u;
  if (UINT32_MAX - minutes < pagesTurned) return UINT32_MAX;
  return minutes + pagesTurned;
}

uint8_t computeLevel(const uint32_t points) {
  const uint32_t gained = points / POINTS_PER_LEVEL;
  const uint32_t maxGain = static_cast<uint32_t>(MAX_LEVEL - START_LEVEL);
  return static_cast<uint8_t>(START_LEVEL + std::min(gained, maxGain));
}

uint8_t computeLevelProgressPct(const uint32_t points) {
  if (computeLevel(points) >= MAX_LEVEL) return 100;
  return static_cast<uint8_t>(((points % POINTS_PER_LEVEL) * 100u) / POINTS_PER_LEVEL);
}

PetStage computeStage(const PetSpecies species, const uint8_t level) {
  const SpeciesSpec* spec = findSpecies(species);
  if (!spec) return PetStage::Stage1;
  if (level >= spec->stages[2].minLevel) return PetStage::Stage3;
  if (level >= spec->stages[1].minLevel) return PetStage::Stage2;
  return PetStage::Stage1;
}

bool recordSession(PetProgress& progress, const uint32_t activeSeconds, const uint16_t pagesRead) {
  if (activeSeconds == 0 && pagesRead == 0) return false;
  if (UINT32_MAX - progress.readingSeconds < activeSeconds) {
    progress.readingSeconds = UINT32_MAX;
  } else {
    progress.readingSeconds += activeSeconds;
  }
  if (UINT32_MAX - progress.pagesTurned < pagesRead) {
    progress.pagesTurned = UINT32_MAX;
  } else {
    progress.pagesTurned += pagesRead;
  }
  const bool qualified = activeSeconds >= MIN_SESSION_SECONDS || pagesRead >= MIN_SESSION_PAGES;
  if (qualified && progress.sessionsCompleted < UINT16_MAX) {
    ++progress.sessionsCompleted;
  }
  return qualified;
}

void markSessionFinished() { sessionFinishedFlag.store(true, std::memory_order_release); }

bool consumeSessionFinished() { return sessionFinishedFlag.exchange(false, std::memory_order_acq_rel); }

uint32_t nextPhraseIndex(const PetProgress& progress) {
  if (!phraseCounterSeeded) {
    phraseCounter = static_cast<uint32_t>(progress.sessionsCompleted) + progress.pagesTurned;
    phraseCounterSeeded = true;
  } else {
    ++phraseCounter;
  }
  return phraseCounter;
}

PetStatus evaluate(const PetSpecies species, const PetProgress& progress, const bool hasOpenBook,
                   const int currentBookProgressPct, const bool justFinishedSession, const uint32_t phraseIndex) {
  PetStatus status{};
  const SpeciesSpec* spec = findSpecies(species);
  if (!spec) return status;

  const uint32_t points = computePoints(progress.readingSeconds, progress.pagesTurned);
  const uint8_t level = computeLevel(points);
  const PetStage stage = computeStage(species, level);
  const size_t stageIdx = static_cast<size_t>(stage);
  const StageSpec& stageSpec = spec->stages[stageIdx];
  const bool newlyEvolved = stageIdx > progress.lastSeenStage;

  status.species = species;
  status.stage = stage;
  status.level = level;
  status.levelProgressPct = computeLevelProgressPct(points);
  status.stageNameId = stageSpec.nameId;
  status.sprite = stageSpec.sprite;
  status.spriteWidth = readingPetSprites::SPRITE_WIDTH;
  status.spriteHeight = readingPetSprites::SPRITE_HEIGHT;
  status.newlyEvolved = newlyEvolved;

  if (newlyEvolved) {
    status.mood = PetMood::Evolved;
    status.phraseId = stageSpec.evolvedPhraseId;
  } else if (justFinishedSession || (hasOpenBook && currentBookProgressPct >= SPARKED_BOOK_PROGRESS_PCT)) {
    status.mood = PetMood::Sparked;
    status.phraseId = pickPhrase(spec->sparkedPhrases, phraseIndex);
  } else if (!hasOpenBook) {
    status.mood = PetMood::Idle;
    status.phraseId = pickPhrase(spec->idlePhrases, phraseIndex);
  } else {
    status.mood = PetMood::Cozy;
    status.phraseId = pickPhrase(spec->cozyPhrases, phraseIndex);
  }

  return status;
}

int maxBubbleTextWidth(const int availableWidth, const int spriteWidth, const int spriteScale, const bool showcase) {
  if (availableWidth <= 0 || spriteWidth <= 0 || spriteScale <= 0) return 0;
  if (showcase) {
    const int maxBubbleW = std::min(MAX_SHOWCASE_BUBBLE_WIDTH, availableWidth);
    if (maxBubbleW < MIN_BUBBLE_WIDTH) return 0;
    return std::max(0, maxBubbleW - 2 * SHOWCASE_BUBBLE_PAD_X);
  }
  const int spriteSpan = spriteWidth * spriteScale;
  const int tailGap = spriteScale >= 2 ? FULL_TAIL_GAP : COMPACT_TAIL_GAP;
  const int maxBubbleW = std::min(MAX_BUBBLE_WIDTH, availableWidth - spriteSpan - tailGap);
  if (maxBubbleW < MIN_BUBBLE_WIDTH) return 0;
  return std::max(0, maxBubbleW - 2 * BUBBLE_PAD_X);
}

int minShowcaseHeight(const int spriteHeight, const int spriteScale, const int phraseLineHeight,
                      const int captionLineHeight, const int bubbleLines) {
  const int safeLines = std::clamp(bubbleLines, 1, 3);
  const int bubbleH = safeLines * phraseLineHeight + 2 * SHOWCASE_BUBBLE_PAD_Y;
  return bubbleH + SHOWCASE_TAIL_GAP + spriteHeight * spriteScale + SHOWCASE_CAPTION_GAP + captionLineHeight +
         SHOWCASE_XP_GAP + XP_BAR_HEIGHT;
}

int minScaledBadgeHeight(const int spriteHeight, const int spriteScale, const int phraseLineHeight,
                         const int captionLineHeight, const int bubbleLines) {
  const int safeLines = std::clamp(bubbleLines, 1, 2);
  const int bubbleH = safeLines * phraseLineHeight + 2 * BUBBLE_PAD_Y;
  return std::max(spriteHeight * spriteScale, bubbleH + CAPTION_GAP + captionLineHeight);
}

int minCompactBadgeHeight(const int spriteHeight, const int lineHeight) {
  return std::max(spriteHeight, lineHeight + 2 * BUBBLE_PAD_Y);
}

BadgeLayout computeShowcaseBadgeLayout(const PetRect availableArea, const int spriteWidth, const int spriteHeight,
                                       const int spriteScale, const int phraseLineHeight, const int captionLineHeight,
                                       const int textWidth, const int bubbleLines, const int captionWidth) {
  constexpr int XP_BAR_SHOWCASE_MIN = 64;
  constexpr int XP_BAR_SHOWCASE_MAX = 120;
  constexpr int TAIL_SLANT_X = 6;

  BadgeLayout out{};
  if (availableArea.width <= 0 || availableArea.height <= 0 || spriteWidth <= 0 || spriteHeight <= 0 ||
      spriteScale < 2 || phraseLineHeight <= 0 || captionLineHeight <= 0) {
    return out;
  }

  const int safeLines = std::clamp(bubbleLines, 1, 3);
  const int scaledSpriteW = spriteWidth * spriteScale;
  const int scaledSpriteH = spriteHeight * spriteScale;
  const int bubbleH = safeLines * phraseLineHeight + 2 * SHOWCASE_BUBBLE_PAD_Y;
  const int totalH =
      minShowcaseHeight(spriteHeight, spriteScale, phraseLineHeight, captionLineHeight, safeLines);
  const int maxTextW = maxBubbleTextWidth(availableArea.width, spriteWidth, spriteScale, /*showcase=*/true);
  if (availableArea.height < totalH || scaledSpriteW > availableArea.width || maxTextW <= 0) {
    return out;
  }

  const int centerX = availableArea.x + availableArea.width / 2;
  const int maxBubbleW = maxTextW + 2 * SHOWCASE_BUBBLE_PAD_X;
  const int desiredBubbleW = std::max({textWidth + 2 * SHOWCASE_BUBBLE_PAD_X, scaledSpriteW + 24, MIN_BUBBLE_WIDTH});
  const int bubbleW = std::min(maxBubbleW, desiredBubbleW);
  const int bubbleX = std::clamp(centerX - bubbleW / 2, availableArea.x, availableArea.x + availableArea.width - bubbleW);
  const int bubbleY = availableArea.y + (availableArea.height - totalH) / 2;

  const int spriteX =
      std::clamp(centerX - scaledSpriteW / 2, availableArea.x, availableArea.x + availableArea.width - scaledSpriteW);
  const int spriteY = bubbleY + bubbleH + SHOWCASE_TAIL_GAP;

  const int clampedCaptionW = std::min(std::max(0, captionWidth), availableArea.width);
  const int captionX = centerX - clampedCaptionW / 2;
  const int captionY = spriteY + scaledSpriteH + SHOWCASE_CAPTION_GAP;

  out.mode = BadgeLayoutMode::Showcase;
  out.spriteScale = spriteScale;
  out.bubbleRect = PetRect{bubbleX, bubbleY, bubbleW, bubbleH};
  out.spriteRect = PetRect{spriteX, spriteY, scaledSpriteW, scaledSpriteH};

  const int tailMinX = bubbleX + SHOWCASE_BUBBLE_RADIUS + 8;
  const int tailMaxX = bubbleX + bubbleW - SHOWCASE_BUBBLE_RADIUS - 8;
  out.tailAnchorX = tailMinX <= tailMaxX ? std::clamp(centerX - 4, tailMinX, tailMaxX) : bubbleX + bubbleW / 2;
  out.tailAnchorY = bubbleY + bubbleH - 1;
  out.tailTipX = std::max(bubbleX + SHOWCASE_BUBBLE_RADIUS, out.tailAnchorX - TAIL_SLANT_X);
  out.tailTipY = out.tailAnchorY + SHOWCASE_TAIL_HEIGHT;

  out.captionX = captionX;
  out.captionY = captionY;

  const int maxBarW = std::min(XP_BAR_SHOWCASE_MAX, availableArea.width - 16);
  if (maxBarW >= XP_BAR_MIN_WIDTH) {
    out.xpBarWidth = std::clamp(clampedCaptionW, std::min(XP_BAR_SHOWCASE_MIN, maxBarW), maxBarW);
    out.xpBarX = centerX - out.xpBarWidth / 2;
    out.xpBarY = captionY + captionLineHeight + SHOWCASE_XP_GAP;
  }

  const int leftX = std::min({bubbleX, spriteX, captionX});
  const int rightX = std::max({bubbleX + bubbleW, spriteX + scaledSpriteW, captionX + clampedCaptionW});
  const int bottomY = out.xpBarWidth > 0 ? out.xpBarY + XP_BAR_HEIGHT : captionY + captionLineHeight;
  out.badgeRect = PetRect{leftX, bubbleY, rightX - leftX, bottomY - bubbleY};
  return out;
}

BadgeLayout computeScaledBadgeLayout(const PetRect availableArea, const int spriteWidth, const int spriteHeight,
                                     const int spriteScale, const int phraseLineHeight, const int captionLineHeight,
                                     const int textWidth, const int bubbleLines, const int captionWidth) {
  constexpr int XP_BAR_GAP = 8;
  constexpr int XP_BAR_MAX_WIDTH = 48;

  BadgeLayout out{};
  if (availableArea.width <= 0 || availableArea.height <= 0 || spriteWidth <= 0 || spriteHeight <= 0 ||
      spriteScale < 2 || phraseLineHeight <= 0 || captionLineHeight <= 0) {
    return out;
  }

  const int safeLines = std::clamp(bubbleLines, 1, 2);
  const int scaledSpriteW = spriteWidth * spriteScale;
  const int scaledSpriteH = spriteHeight * spriteScale;
  const int bubbleH = safeLines * phraseLineHeight + 2 * BUBBLE_PAD_Y;
  const int totalH = minScaledBadgeHeight(spriteHeight, spriteScale, phraseLineHeight, captionLineHeight, safeLines);
  const int maxTextW = maxBubbleTextWidth(availableArea.width, spriteWidth, spriteScale, /*showcase=*/false);
  if (availableArea.height < totalH || maxTextW <= 0) {
    return out;
  }

  const int rightEdge = availableArea.x + availableArea.width;
  const int bottomEdge = availableArea.y + availableArea.height;
  const int maxBubbleW = maxTextW + 2 * BUBBLE_PAD_X;
  const int minForCaption = captionWidth > 0 ? captionWidth + XP_BAR_GAP + XP_BAR_MIN_WIDTH + 8 : 0;
  const int desiredBubbleW = std::max({textWidth + 2 * BUBBLE_PAD_X, minForCaption, MIN_BUBBLE_WIDTH});
  const int bubbleW = std::min(maxBubbleW, desiredBubbleW);

  const int spriteX = rightEdge - scaledSpriteW;
  const int spriteY = bottomEdge - scaledSpriteH;
  const int captionY = bottomEdge - captionLineHeight;
  const int bubbleY = captionY - CAPTION_GAP - bubbleH;
  const int bubbleX = spriteX - FULL_TAIL_GAP - bubbleW;

  out.mode = BadgeLayoutMode::SideBySide;
  out.spriteScale = spriteScale;
  out.spriteRect = PetRect{spriteX, spriteY, scaledSpriteW, scaledSpriteH};
  out.bubbleRect = PetRect{bubbleX, bubbleY, bubbleW, bubbleH};
  out.tailAnchorX = bubbleX + bubbleW - 1;
  const int tailMinY = bubbleY + BUBBLE_RADIUS + 4;
  const int tailMaxY = bubbleY + bubbleH - BUBBLE_RADIUS - 4;
  out.tailAnchorY =
      tailMinY <= tailMaxY ? std::clamp(spriteY + scaledSpriteH / 3, tailMinY, tailMaxY) : bubbleY + bubbleH / 2;
  out.tailTipX = spriteX - 2;
  out.tailTipY = out.tailAnchorY;
  out.captionX = bubbleX + 4;
  out.captionY = captionY;

  const int barX = out.captionX + captionWidth + XP_BAR_GAP;
  const int barAvail = (bubbleX + bubbleW - 4) - barX;
  if (barAvail >= XP_BAR_MIN_WIDTH) {
    out.xpBarX = barX;
    out.xpBarWidth = std::min(XP_BAR_MAX_WIDTH, barAvail);
    out.xpBarY = captionY + (captionLineHeight - XP_BAR_HEIGHT) / 2;
  }

  const int topY = std::min(spriteY, bubbleY);
  out.badgeRect = PetRect{bubbleX, topY, rightEdge - bubbleX, bottomEdge - topY};
  return out;
}

BadgeLayout computeCompactBadgeLayout(const PetRect availableArea, const int spriteWidth, const int spriteHeight,
                                      const int lineHeight, const int textWidth) {
  BadgeLayout out{};
  if (availableArea.width <= 0 || availableArea.height <= 0 || spriteWidth <= 0 || spriteHeight <= 0 ||
      lineHeight <= 0) {
    return out;
  }

  const int compactBubbleH = minCompactBadgeHeight(spriteHeight, lineHeight);
  const int maxTextW = maxBubbleTextWidth(availableArea.width, spriteWidth, /*spriteScale=*/1, /*showcase=*/false);
  if (availableArea.height < compactBubbleH || maxTextW <= 0) {
    return out;
  }

  const int rightEdge = availableArea.x + availableArea.width;
  const int bottomEdge = availableArea.y + availableArea.height;
  const int maxBubbleW = maxTextW + 2 * BUBBLE_PAD_X;
  const int bubbleW = std::min(maxBubbleW, std::max(textWidth + 2 * BUBBLE_PAD_X, MIN_BUBBLE_WIDTH));

  const int spriteX = rightEdge - spriteWidth;
  const int spriteY = bottomEdge - spriteHeight;
  const int bubbleY = bottomEdge - compactBubbleH;
  const int bubbleX = spriteX - COMPACT_TAIL_GAP - bubbleW;

  out.mode = BadgeLayoutMode::Compact;
  out.spriteScale = 1;
  out.spriteRect = PetRect{spriteX, spriteY, spriteWidth, spriteHeight};
  out.bubbleRect = PetRect{bubbleX, bubbleY, bubbleW, compactBubbleH};
  out.tailAnchorX = bubbleX + bubbleW - 1;
  out.tailAnchorY = bubbleY + compactBubbleH / 2;
  out.tailTipX = spriteX - 1;
  out.tailTipY = out.tailAnchorY;

  const int topY = std::min(spriteY, bubbleY);
  out.badgeRect = PetRect{bubbleX, topY, rightEdge - bubbleX, bottomEdge - topY};
  return out;
}

}  // namespace readingPet
