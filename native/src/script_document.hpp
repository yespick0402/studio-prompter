#pragma once
#include "script_txt.hpp"
#include "output_geometry.hpp"
#include <QTextDocument>
#include <QColor>
#include <memory>

namespace prompter::txt {
// Caller-owned document-wide choices (never sampled from caret/selection).
// Font and blank spacing are captured from the actual document.
struct DocumentBaseline {
    QJsonObject settings;
};
struct CaptureResult {
    Script script;
    QString diagnostic;
    bool ok() const {return diagnostic.isEmpty();}
};
struct StagedDocument {
    std::unique_ptr<QTextDocument> document;
    QJsonObject settings;
    QColor background;
    std::optional<output::Geometry> geometry;
    QString diagnostic;
    bool ok() const {return bool(document)&&diagnostic.isEmpty();}
};
DocumentBaseline liveBaseline(const QTextDocument &document,const QColor &background);
// Explicit geometry baseline; no device or transient playback state.
DocumentBaseline liveBaseline(const QTextDocument &document,const QColor &background,const output::Geometry &geometry);
// Read-only, document owner's thread. Explicit baseline for brushes/row/align.
CaptureResult captureDocument(const QTextDocument &document,const DocumentBaseline &baseline,const QColor &background,OutputSchema schema=OutputSchema::Classic);
// Owner-thread structural extraction only. Value must pass encode() on the
// worker before being published or persisted. Never treat ok() as schema validation.
CaptureResult captureDocumentValue(const QTextDocument &document,const DocumentBaseline &baseline,const QColor &background);
// Pure text export is independent of format representability. No mutation,
// no metadata, canonical UTF-8 and exact raw paragraphs (including NBSP).
EncodeResult exportPlainDocument(const QTextDocument &document);
// Stage new global settings over existing text, retaining meaningful local
// overrides relative to the old baseline. No mutation of the live document.
StagedDocument stageRebasedSettings(const QTextDocument &document,const DocumentBaseline &oldBaseline,
    const QColor &oldBackground,const QJsonObject &newSettings,OutputSchema schema=OutputSchema::Geometry);
// Builds a detached document. Plain input uses only supplied global baseline.
// Never touches a live document, its cursor, history, dirty state or renderer.
StagedDocument stageDocument(const Script &script,const DocumentBaseline &plainBaseline,OutputSchema schema=OutputSchema::Classic);
}
