#include "components/ReadingPetBadge.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "fontIds.h"

namespace readingPetBadge {
namespace {

void drawSprite2Bit(const GfxRenderer& renderer, const uint8_t* data, const int width, const int height, const int ox,
                    const int oy, const int scale) {
  if (!data || width <= 0 || height <= 0 || scale <= 0) return;
  const int rowBytes = (width + 3) / 4;
  for (int sy = 0; sy < height; ++sy) {
    const uint8_t* row = data + sy * rowBytes;
    for (int sx = 0; sx < width; ++sx) {
      const uint8_t pxVal = (row[sx >> 2] >> (6 - ((sx & 3) << 1))) & 0x03u;
      if (pxVal == 0) continue;
      for (int dy = 0; dy < scale; ++dy) {
        const int py = oy + sy * scale + dy;
        for (int dx = 0; dx < scale; ++dx) {
          const int px = ox + sx * scale + dx;
          if (pxVal == 3) {
            renderer.drawPixel(px, py, true);
          } else if (pxVal == 1) {
            renderer.drawPixel(px, py, false);
          } else {
            renderer.drawPixel(px, py, ((px + py) & 1) == 0);
          }
        }
      }
    }
  }
}

void drawSpeechBubble(const GfxRenderer& renderer, const readingPet::BadgeLayout& layout) {
  const auto& bubble = layout.bubbleRect;
  const int maxRadius =
      layout.mode == readingPet::BadgeLayoutMode::Showcase ? readingPet::SHOWCASE_BUBBLE_RADIUS
                                                           : readingPet::BUBBLE_RADIUS;
  const int radius = std::min(maxRadius, std::min(bubble.width, bubble.height) / 3);
  renderer.fillRoundedRect(bubble.x, bubble.y, bubble.width, bubble.height, radius, Color::White);
  renderer.drawRoundedRect(bubble.x, bubble.y, bubble.width, bubble.height, 1, radius, true);

  if (layout.mode == readingPet::BadgeLayoutMode::Showcase) {
    constexpr int halfBase = 6;
    const int bottomEdge = bubble.y + bubble.height - 1;
    const int leftX = std::max(bubble.x + radius + 1, layout.tailAnchorX - halfBase);
    const int rightX = std::min(bubble.x + bubble.width - 2 - radius, layout.tailAnchorX + halfBase);
    if (layout.tailTipY <= bottomEdge + 1 || rightX <= leftX) return;
    for (int x = leftX + 1; x < rightX; ++x) {
      renderer.drawPixel(x, bottomEdge, false);
    }
    renderer.drawLine(leftX, bottomEdge, layout.tailTipX, layout.tailTipY, true);
    renderer.drawLine(rightX, bottomEdge, layout.tailTipX, layout.tailTipY, true);
    return;
  }

  const int rightEdge = bubble.x + bubble.width - 1;
  constexpr int halfBase = 4;
  const int topY = std::max(bubble.y + radius, layout.tailAnchorY - halfBase);
  const int botY = std::min(bubble.y + bubble.height - 1 - radius, layout.tailAnchorY + halfBase);
  if (layout.tailTipX <= rightEdge + 1 || botY <= topY) return;
  for (int y = topY + 1; y < botY; ++y) {
    renderer.drawPixel(rightEdge, y, false);
  }
  const int midY = (topY + botY) / 2;
  renderer.drawLine(rightEdge, topY, layout.tailTipX, midY, true);
  renderer.drawLine(rightEdge, botY, layout.tailTipX, midY, true);
}

}  // namespace

Rect draw(const GfxRenderer& renderer, const Rect availableArea, const readingPet::PetStatus& status) {
  if (status.species == readingPet::PetSpecies::None || !status.sprite) {
    return Rect{};
  }

  const int smallLineH = renderer.getLineHeight(SMALL_FONT_ID);
  if (smallLineH <= 0) return Rect{};

  // Early-out before any text measurement or wrapping when even compact mode cannot fit.
  const int compactMaxTextW =
      readingPet::maxBubbleTextWidth(availableArea.width, status.spriteWidth, /*spriteScale=*/1, /*showcase=*/false);
  const int showcaseMaxTextW =
      readingPet::maxBubbleTextWidth(availableArea.width, status.spriteWidth, /*spriteScale=*/2, /*showcase=*/true);
  if (availableArea.height < readingPet::minCompactBadgeHeight(status.spriteHeight, smallLineH) ||
      (compactMaxTextW <= 0 && showcaseMaxTextW <= 0)) {
    return Rect{};
  }

  const char* phrase = I18N.get(status.phraseId);
  const char* stageName = I18N.get(status.stageNameId);
  const readingPet::PetRect area{availableArea.x, availableArea.y, availableArea.width, availableArea.height};

  char caption[40];
  snprintf(caption, sizeof(caption), tr(STR_PET_LEVEL_FORMAT), stageName, static_cast<unsigned>(status.level));

  std::vector<std::string> lines;
  readingPet::BadgeLayout layout{};
  int phraseFontId = SMALL_FONT_ID;
  int phraseLineH = smallLineH;
  int captionFontId = SMALL_FONT_ID;
  EpdFontFamily::Style captionStyle = EpdFontFamily::REGULAR;
  int captionWidth = 0;

  // 1) Prefer Showcase (speech bubble with downward tail -> large sprite ->
  // bold name/level + XP bar) in the split-column right panel.
  const int ui10LineH = renderer.getLineHeight(UI_10_FONT_ID);
  const int scFontId = ui10LineH > 0 ? UI_10_FONT_ID : SMALL_FONT_ID;
  const int scLineH = ui10LineH > 0 ? ui10LineH : smallLineH;
  const EpdFontFamily::Style scCaptionStyle = ui10LineH > 0 ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  if (showcaseMaxTextW > 0 &&
      availableArea.height >= readingPet::minShowcaseHeight(status.spriteHeight, 2, scLineH, scLineH, 1)) {
    auto wrapped = renderer.wrappedText(scFontId, phrase, showcaseMaxTextW, 3);
    int measuredTextW = 0;
    for (const auto& line : wrapped) {
      measuredTextW = std::max(measuredTextW, renderer.getTextWidth(scFontId, line.c_str()));
    }
    const int scCaptionW = renderer.getTextWidth(scFontId, caption, scCaptionStyle);

    for (const int scale : {4, 3, 2}) {
      layout = readingPet::computeShowcaseBadgeLayout(area, status.spriteWidth, status.spriteHeight, scale, scLineH,
                                                      scLineH, measuredTextW, static_cast<int>(wrapped.size()),
                                                      scCaptionW);
      if (layout.mode != readingPet::BadgeLayoutMode::Hidden) {
        lines = std::move(wrapped);
        phraseFontId = scFontId;
        phraseLineH = scLineH;
        captionFontId = scFontId;
        captionStyle = scCaptionStyle;
        captionWidth = scCaptionW;
        break;
      }
    }
  }

  // 2) Side-by-side 2x fallback (horizontal bands such as Cover Grid).
  if (layout.mode == readingPet::BadgeLayoutMode::Hidden) {
    const int sideMaxTextW =
        readingPet::maxBubbleTextWidth(availableArea.width, status.spriteWidth, /*spriteScale=*/2, /*showcase=*/false);
    if (sideMaxTextW > 0 &&
        availableArea.height >= readingPet::minScaledBadgeHeight(status.spriteHeight, 2, smallLineH, smallLineH, 1)) {
      auto wrapped = renderer.wrappedText(SMALL_FONT_ID, phrase, sideMaxTextW, 2);
      int measuredTextW = 0;
      for (const auto& line : wrapped) {
        measuredTextW = std::max(measuredTextW, renderer.getTextWidth(SMALL_FONT_ID, line.c_str()));
      }
      const int smallCaptionW = renderer.getTextWidth(SMALL_FONT_ID, caption);
      layout = readingPet::computeScaledBadgeLayout(area, status.spriteWidth, status.spriteHeight, 2, smallLineH,
                                                    smallLineH, measuredTextW, static_cast<int>(wrapped.size()),
                                                    smallCaptionW);
      if (layout.mode != readingPet::BadgeLayoutMode::Hidden) {
        lines = std::move(wrapped);
        phraseFontId = SMALL_FONT_ID;
        phraseLineH = smallLineH;
        captionFontId = SMALL_FONT_ID;
        captionStyle = EpdFontFamily::REGULAR;
        captionWidth = smallCaptionW;
      }
    }
  }

  // 3) Compact 1x fallback for ultra-tight horizontal bands (30..70 px).
  if (layout.mode == readingPet::BadgeLayoutMode::Hidden) {
    if (compactMaxTextW <= 0) return Rect{};
    lines.clear();
    std::string oneLine = renderer.truncatedText(SMALL_FONT_ID, phrase, compactMaxTextW);
    const int measuredTextW = renderer.getTextWidth(SMALL_FONT_ID, oneLine.c_str());
    layout = readingPet::computeCompactBadgeLayout(area, status.spriteWidth, status.spriteHeight, smallLineH,
                                                   measuredTextW);
    if (layout.mode == readingPet::BadgeLayoutMode::Hidden) return Rect{};
    lines.push_back(std::move(oneLine));
    phraseFontId = SMALL_FONT_ID;
    phraseLineH = smallLineH;
  }

  drawSpeechBubble(renderer, layout);

  const int totalTextH = static_cast<int>(lines.size()) * phraseLineH;
  int textY = layout.bubbleRect.y + (layout.bubbleRect.height - totalTextH) / 2;
  const bool centerLines = layout.mode == readingPet::BadgeLayoutMode::Showcase;
  for (const auto& line : lines) {
    const int lineX = centerLines
                          ? layout.bubbleRect.x +
                                std::max(readingPet::SHOWCASE_BUBBLE_PAD_X,
                                         (layout.bubbleRect.width - renderer.getTextWidth(phraseFontId, line.c_str())) /
                                             2)
                          : layout.bubbleRect.x + readingPet::BUBBLE_PAD_X;
    renderer.drawText(phraseFontId, lineX, textY, line.c_str(), true);
    textY += phraseLineH;
  }

  if (layout.mode != readingPet::BadgeLayoutMode::Compact) {
    const int maxCaptionW = layout.mode == readingPet::BadgeLayoutMode::Showcase
                                ? availableArea.width
                                : std::max(0, layout.bubbleRect.x + layout.bubbleRect.width - layout.captionX);
    if (captionWidth > maxCaptionW) {
      const std::string truncatedCaption = renderer.truncatedText(captionFontId, caption, maxCaptionW, captionStyle);
      const int drawX =
          layout.mode == readingPet::BadgeLayoutMode::Showcase
              ? availableArea.x +
                    std::max(0, (availableArea.width -
                                 renderer.getTextWidth(captionFontId, truncatedCaption.c_str(), captionStyle)) /
                                    2)
              : layout.captionX;
      renderer.drawText(captionFontId, drawX, layout.captionY, truncatedCaption.c_str(), true, captionStyle);
    } else {
      renderer.drawText(captionFontId, layout.captionX, layout.captionY, caption, true, captionStyle);
    }
    if (layout.xpBarWidth >= readingPet::XP_BAR_MIN_WIDTH) {
      renderer.drawRect(layout.xpBarX, layout.xpBarY, layout.xpBarWidth, readingPet::XP_BAR_HEIGHT, true);
      const int innerW = layout.xpBarWidth - 2;
      const int fillW = (innerW * status.levelProgressPct) / 100;
      if (fillW > 0) {
        renderer.fillRect(layout.xpBarX + 1, layout.xpBarY + 1, fillW, readingPet::XP_BAR_HEIGHT - 2, true);
      }
    }
  }

  drawSprite2Bit(renderer, status.sprite, status.spriteWidth, status.spriteHeight, layout.spriteRect.x,
                 layout.spriteRect.y, layout.spriteScale);

  return Rect{layout.badgeRect.x, layout.badgeRect.y, layout.badgeRect.width, layout.badgeRect.height};
}

}  // namespace readingPetBadge
