#pragma once

#include "format/city/CityTxt.h"

#include <string>
#include <string_view>

namespace geck {

/// Sets `world_pos=x,y` of the `[Area NN]` section with index @p areaIndex in the text of a
/// city.txt, and returns the new text. Everything else is kept byte for byte: comments, spacing,
/// the line endings and the code page, so a mod's own file stays as its author wrote it. The value
/// is replaced up to an inline `;` comment, which stays where it was. A section without the key gets
/// it right under its header. Text without the section comes back unchanged.
std::string withWorldPos(const std::string& cityTxt, int areaIndex, int x, int y);

/// Sets `size=` (Small, Medium or Large, spelled as the shipped city.txt spells it) of the
/// `[Area NN]` section with index @p areaIndex, keeping the rest of the text as withWorldPos does.
std::string withAreaSize(const std::string& cityTxt, int areaIndex, CityAreaSize size);

/// The general form of both: sets `key=value` in the `[Area NN]` section, matching the key in any
/// case and spacing, and adds it under the header when the section lacks it.
std::string withAreaValue(const std::string& cityTxt, int areaIndex, std::string_view key, const std::string& value);

} // namespace geck
