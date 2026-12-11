#include <gtest/gtest.h>

#include <climits>

#include "images/ReadingPetSprites.h"
#include "util/ReadingPet.h"

namespace {

using namespace readingPet;

TEST(ReadingPet, MapsSettingValuesSafely) {
  EXPECT_EQ(speciesFromSetting(0), PetSpecies::None);
  EXPECT_EQ(speciesFromSetting(1), PetSpecies::Charmander);
  EXPECT_EQ(speciesFromSetting(2), PetSpecies::None);
  EXPECT_EQ(speciesFromSetting(255), PetSpecies::None);
}

TEST(ReadingPet, ComputesPointsLevelsAndClampsOverflow) {
  EXPECT_EQ(computePoints(0, 0), 0u);
  EXPECT_EQ(computePoints(59, 0), 0u);
  EXPECT_EQ(computePoints(60, 4), 5u);
  EXPECT_EQ(computePoints(3600, 100), 160u);
  EXPECT_EQ(computePoints(UINT32_MAX, UINT32_MAX), UINT32_MAX);

  EXPECT_EQ(computeLevel(0), START_LEVEL);
  EXPECT_EQ(computeLevel(POINTS_PER_LEVEL - 1), START_LEVEL);
  EXPECT_EQ(computeLevel(POINTS_PER_LEVEL), START_LEVEL + 1);
  EXPECT_EQ(computeLevel(165), STAGE2_MIN_LEVEL);
  EXPECT_EQ(computeLevel(465), STAGE3_MIN_LEVEL);
  EXPECT_EQ(computeLevel(UINT32_MAX), MAX_LEVEL);

  EXPECT_EQ(computeLevelProgressPct(0), 0u);
  EXPECT_EQ(computeLevelProgressPct(POINTS_PER_LEVEL / 2), (POINTS_PER_LEVEL / 2) * 100u / POINTS_PER_LEVEL);
  EXPECT_EQ(computeLevelProgressPct(UINT32_MAX), 100u);
}

TEST(ReadingPet, RecordsSessionsWithThresholdAndSaturation) {
  PetProgress progress{};
  EXPECT_FALSE(recordSession(progress, 0, 0));
  EXPECT_EQ(progress.sessionsCompleted, 0u);

  // Below session threshold still credits active time/pages without counting a full session.
  EXPECT_FALSE(recordSession(progress, MIN_SESSION_SECONDS - 1, MIN_SESSION_PAGES - 1));
  EXPECT_EQ(progress.readingSeconds, MIN_SESSION_SECONDS - 1);
  EXPECT_EQ(progress.pagesTurned, static_cast<uint32_t>(MIN_SESSION_PAGES - 1));
  EXPECT_EQ(progress.sessionsCompleted, 0u);

  // Qualifying by duration counts as a session.
  EXPECT_TRUE(recordSession(progress, MIN_SESSION_SECONDS, 1));
  EXPECT_EQ(progress.sessionsCompleted, 1u);

  // Qualifying by forward pages also counts as a session.
  EXPECT_TRUE(recordSession(progress, 0, MIN_SESSION_PAGES));
  EXPECT_EQ(progress.sessionsCompleted, 2u);

  // Saturates instead of wrapping on extreme values.
  progress.readingSeconds = UINT32_MAX - 5;
  progress.pagesTurned = UINT32_MAX - 2;
  progress.sessionsCompleted = UINT16_MAX;
  EXPECT_TRUE(recordSession(progress, 20, 10));
  EXPECT_EQ(progress.readingSeconds, UINT32_MAX);
  EXPECT_EQ(progress.pagesTurned, UINT32_MAX);
  EXPECT_EQ(progress.sessionsCompleted, UINT16_MAX);
}

TEST(ReadingPet, SessionFinishedFlagConsumesOnce) {
  consumeSessionFinished();  // normalize starting state
  EXPECT_FALSE(consumeSessionFinished());
  markSessionFinished();
  EXPECT_TRUE(consumeSessionFinished());
  EXPECT_FALSE(consumeSessionFinished());
}

TEST(ReadingPet, EvolvesAtCanonicalPokemonLevels) {
  EXPECT_EQ(computeStage(PetSpecies::Charmander, 5), PetStage::Stage1);
  EXPECT_EQ(computeStage(PetSpecies::Charmander, 15), PetStage::Stage1);
  EXPECT_EQ(computeStage(PetSpecies::Charmander, 16), PetStage::Stage2);
  EXPECT_EQ(computeStage(PetSpecies::Charmander, 35), PetStage::Stage2);
  EXPECT_EQ(computeStage(PetSpecies::Charmander, 36), PetStage::Stage3);
  EXPECT_EQ(computeStage(PetSpecies::Charmander, 100), PetStage::Stage3);
}

TEST(ReadingPet, DisabledSpeciesReturnsEmptyStatus) {
  const PetProgress progress{3600, 200, 5, 0};
  const PetStatus status = evaluate(PetSpecies::None, progress, true, 50, true, 0);
  EXPECT_EQ(status.species, PetSpecies::None);
  EXPECT_EQ(status.sprite, nullptr);
  EXPECT_FALSE(status.newlyEvolved);
}

TEST(ReadingPet, MoodAndPhraseRotationFollowReadingState) {
  const PetProgress starter{};

  const PetStatus idle0 = evaluate(PetSpecies::Charmander, starter, false, -1, false, 0);
  const PetStatus idle1 = evaluate(PetSpecies::Charmander, starter, false, -1, false, 1);
  EXPECT_EQ(idle0.mood, PetMood::Idle);
  EXPECT_EQ(idle0.stage, PetStage::Stage1);
  EXPECT_EQ(idle0.stageNameId, StrId::STR_PET_CHARMANDER);
  EXPECT_EQ(idle0.sprite, readingPetSprites::CHARMANDER);
  EXPECT_NE(idle0.phraseId, idle1.phraseId);

  const PetStatus cozy0 = evaluate(PetSpecies::Charmander, starter, true, 42, false, 0);
  const PetStatus cozy1 = evaluate(PetSpecies::Charmander, starter, true, 42, false, 1);
  EXPECT_EQ(cozy0.mood, PetMood::Cozy);
  EXPECT_NE(cozy0.phraseId, cozy1.phraseId);

  const PetStatus nearEnd = evaluate(PetSpecies::Charmander, starter, true, SPARKED_BOOK_PROGRESS_PCT, false, 0);
  EXPECT_EQ(nearEnd.mood, PetMood::Sparked);

  const PetStatus afterSession = evaluate(PetSpecies::Charmander, starter, true, 15, true, 2);
  EXPECT_EQ(afterSession.mood, PetMood::Sparked);
}

TEST(ReadingPet, TriggersEvolutionCelebrationOncePerNewStage) {
  // 165 points -> Lv.16 -> Charmeleon.
  PetProgress progress{90 * 60, 75, 4, 0};
  const PetStatus evolved2 = evaluate(PetSpecies::Charmander, progress, true, 50, true, 0);
  EXPECT_EQ(evolved2.stage, PetStage::Stage2);
  EXPECT_EQ(evolved2.mood, PetMood::Evolved);
  EXPECT_TRUE(evolved2.newlyEvolved);
  EXPECT_EQ(evolved2.stageNameId, StrId::STR_PET_CHARMELEON);
  EXPECT_EQ(evolved2.phraseId, StrId::STR_PET_CHARMANDER_EVOLVED_2);
  EXPECT_EQ(evolved2.sprite, readingPetSprites::CHARMELEON);

  // Once lastSeenStage catches up, subsequent visits return normal moods with Charmeleon sprite.
  progress.lastSeenStage = static_cast<uint8_t>(PetStage::Stage2);
  const PetStatus settled2 = evaluate(PetSpecies::Charmander, progress, true, 50, false, 0);
  EXPECT_EQ(settled2.stage, PetStage::Stage2);
  EXPECT_EQ(settled2.mood, PetMood::Cozy);
  EXPECT_FALSE(settled2.newlyEvolved);
  EXPECT_EQ(settled2.sprite, readingPetSprites::CHARMELEON);

  // 465 points -> Lv.36 -> Charizard.
  progress.readingSeconds = 240 * 60;
  progress.pagesTurned = 225;
  const PetStatus evolved3 = evaluate(PetSpecies::Charmander, progress, true, 50, false, 0);
  EXPECT_EQ(evolved3.stage, PetStage::Stage3);
  EXPECT_EQ(evolved3.mood, PetMood::Evolved);
  EXPECT_TRUE(evolved3.newlyEvolved);
  EXPECT_EQ(evolved3.stageNameId, StrId::STR_PET_CHARIZARD);
  EXPECT_EQ(evolved3.phraseId, StrId::STR_PET_CHARMANDER_EVOLVED_3);
  EXPECT_EQ(evolved3.sprite, readingPetSprites::CHARIZARD);
}

TEST(ReadingPet, LayoutFitsShowcaseSideBySideCompactAndTinyFonts) {
  // Split-column right half on Lyra 3 Covers (480x800 -> x=265..460, y=372..754 -> 195x382):
  // Showcase fits 4x sprite (112x112) centered below the speech bubble with downward tail and bold caption + XP bar.
  const PetRect showcaseCol{265, 372, 195, 382};
  EXPECT_GT(maxBubbleTextWidth(showcaseCol.width, 28, 4, true), 0);
  const BadgeLayout showcase = computeShowcaseBadgeLayout(showcaseCol, 28, 28, 4, 20, 20, 160, 2, 136);
  EXPECT_EQ(showcase.mode, BadgeLayoutMode::Showcase);
  EXPECT_EQ(showcase.spriteScale, 4);
  EXPECT_EQ(showcase.spriteRect.width, 112);
  EXPECT_EQ(showcase.spriteRect.height, 112);
  EXPECT_LE(showcase.bubbleRect.y + showcase.bubbleRect.height, showcase.spriteRect.y);
  EXPECT_GT(showcase.tailTipY, showcase.bubbleRect.y + showcase.bubbleRect.height - 1);
  EXPECT_LE(showcase.tailTipY, showcase.spriteRect.y);
  EXPECT_GE(showcase.captionY, showcase.spriteRect.y + showcase.spriteRect.height);
  EXPECT_GE(showcase.xpBarWidth, 64);
  EXPECT_GE(showcase.badgeRect.x, showcaseCol.x);
  EXPECT_LE(showcase.badgeRect.x + showcase.badgeRect.width, showcaseCol.x + showcaseCol.width);
  EXPECT_GE(showcase.badgeRect.y, showcaseCol.y);
  EXPECT_LE(showcase.badgeRect.y + showcase.badgeRect.height, showcaseCol.y + showcaseCol.height);

  // Classic theme right half (195x294): 4x Showcase with 3-line bubble still fits cleanly inside the column.
  const PetRect classicCol{265, 460, 195, 294};
  const BadgeLayout classicShowcase = computeShowcaseBadgeLayout(classicCol, 28, 28, 4, 20, 20, 170, 3, 140);
  EXPECT_EQ(classicShowcase.mode, BadgeLayoutMode::Showcase);
  EXPECT_EQ(classicShowcase.spriteScale, 4);
  EXPECT_GE(classicShowcase.badgeRect.y, classicCol.y);
  EXPECT_LE(classicShowcase.badgeRect.y + classicShowcase.badgeRect.height, classicCol.y + classicCol.height);

  // Shorter horizontal band (e.g. Cover Grid strip 440x86): Showcase rejects, 2x SideBySide fits cleanly.
  const PetRect coverGridStrip{20, 620, 440, 86};
  EXPECT_EQ(computeShowcaseBadgeLayout(coverGridStrip, 28, 28, 2, 20, 20, 160, 1, 110).mode, BadgeLayoutMode::Hidden);
  const BadgeLayout side2x = computeScaledBadgeLayout(coverGridStrip, 28, 28, 2, 20, 20, 180, 2, 110);
  EXPECT_EQ(side2x.mode, BadgeLayoutMode::SideBySide);
  EXPECT_EQ(side2x.spriteScale, 2);
  EXPECT_GE(side2x.badgeRect.y, coverGridStrip.y);
  EXPECT_EQ(side2x.badgeRect.x + side2x.badgeRect.width, coverGridStrip.x + coverGridStrip.width);

  // Compact custom SD UI font (lineHeight <= 13, 1-line bubble) keeps tail Y valid without clamp UB.
  const BadgeLayout smallFont = computeScaledBadgeLayout(coverGridStrip, 28, 28, 2, 12, 12, 120, 1, 90);
  EXPECT_EQ(smallFont.mode, BadgeLayoutMode::SideBySide);
  EXPECT_GE(smallFont.tailAnchorY, smallFont.bubbleRect.y);
  EXPECT_LE(smallFont.tailAnchorY, smallFont.bubbleRect.y + smallFont.bubbleRect.height);

  // Ultra-tight horizontal strip (440x30): only 1x Compact fits cleanly.
  const PetRect tight{20, 727, 440, 30};
  EXPECT_EQ(computeScaledBadgeLayout(tight, 28, 28, 2, 20, 20, 200, 1, 110).mode, BadgeLayoutMode::Hidden);
  const BadgeLayout compact = computeCompactBadgeLayout(tight, 28, 28, 20, 200);
  EXPECT_EQ(compact.mode, BadgeLayoutMode::Compact);
  EXPECT_EQ(compact.spriteScale, 1);
  EXPECT_GE(compact.badgeRect.y, tight.y);
  EXPECT_EQ(compact.badgeRect.y + compact.badgeRect.height, tight.y + tight.height);

  // Insufficient vertical or horizontal room hides cleanly.
  EXPECT_EQ(computeCompactBadgeLayout(PetRect{20, 740, 440, 20}, 28, 28, 20, 150).mode, BadgeLayoutMode::Hidden);
  EXPECT_EQ(maxBubbleTextWidth(100, 28, 1), 0);
  EXPECT_EQ(computeCompactBadgeLayout(PetRect{20, 600, 100, 100}, 28, 28, 20, 150).mode, BadgeLayoutMode::Hidden);
}

}  // namespace
