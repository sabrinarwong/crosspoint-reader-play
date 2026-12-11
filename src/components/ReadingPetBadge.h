#pragma once

#include "components/themes/BaseTheme.h"
#include "util/ReadingPet.h"

class GfxRenderer;

namespace readingPetBadge {

// Draws the active pet sprite, speech bubble, and level/XP indicator into
// availableArea. Chooses the tall Showcase layout (speech bubble with downward
// tail -> large sprite -> bold name/level + XP bar) in split-column panels, and
// falls back to SideBySide / Compact in shorter horizontal strips (Cover Grid).
// Returns the drawn rect for touch hit-testing, or an empty rect when hidden.
Rect draw(const GfxRenderer& renderer, Rect availableArea, const readingPet::PetStatus& status);

}  // namespace readingPetBadge
