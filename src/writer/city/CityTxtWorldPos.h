#pragma once

#include <string>

namespace geck {

/// Sets `world_pos=x,y` of the `[Area NN]` section with index @p areaIndex in the text of a
/// city.txt, and returns the new text. Everything else is kept byte for byte: comments, spacing,
/// the line endings and the code page, so a mod's own file stays as its author wrote it. The value
/// is replaced up to an inline `;` comment, which stays where it was. A section without the key gets
/// it right under its header. Text without the section comes back unchanged.
std::string withWorldPos(const std::string& cityTxt, int areaIndex, int x, int y);

} // namespace geck
