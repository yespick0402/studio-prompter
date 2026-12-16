#pragma once
#include "layout.hpp"
#include "script_markers.hpp"
namespace prompter::markers {
// Value-only hidden glyph paint overrides. Preserve original UTF-16 text,
// all shaping/font metrics and paragraph data; never alter the editor.
BlockInput hiddenBlock(const BlockInput &source);
// Non-destructive zero-width projection, relative UTF-16 indices.
struct ReadingProjection {
    BlockInput block;
    QVector<int> sourceUnits;
    int sourceLength=0;
    int sourceBoundary(int projected) const;
    int projectedBoundary(int source) const;
};
ReadingProjection projectReadingBlock(const BlockInput &source);
// Try literal token and minimal delimiters, accepting only an insertion
// that preserves the exact projected body and every existing marker.
std::optional<QString> readingInsertion(const QString &paragraph,int at,const QString &number);
// Compare all geometry independently of row raster or generation.
bool sameRowGeometry(const Snapshot &a,const Snapshot &b);
}
