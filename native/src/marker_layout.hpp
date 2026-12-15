#pragma once
#include "layout.hpp"
#include "script_markers.hpp"
namespace prompter::markers {
// Value-only hidden glyph paint overrides. Preserve original UTF-16 text,
// all shaping/font metrics and paragraph data; never alter the editor.
BlockInput hiddenBlock(const BlockInput &source);
// Compare all geometry independently of row raster or generation.
bool sameRowGeometry(const Snapshot &a,const Snapshot &b);
}
