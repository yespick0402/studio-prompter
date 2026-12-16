#pragma once
#include "output_geometry.hpp"
#include <QImage>
#include <QHash>
#include <cmath>
#include <QByteArray>
#include <QTextDocument>
#include <QTextLayout>
#include <QVector>
#include <atomic>
#include <memory>
#include <utility>
#include <algorithm>
#include <stdexcept>

namespace prompter {
struct BlockInput {
    int offset=0;
    QString text;
    QFont emptyFont;
    Qt::Alignment alignment=Qt::AlignLeft;
    double rowFactor=1.5,blankFactor=0.3;
    bool enter=false;
    QList<QTextLayout::FormatRange> formats;
    bool sameContent(const BlockInput &other) const;
    bool sameRasterContent(const BlockInput &other) const;
};
struct LayoutInput {
    QFont font; QVector<BlockInput> blocks;
    // Absent: historical explicit width/height/symmetric margin API.
    // Present: canonical output reference geometry overrides those arguments.
    std::optional<output::Geometry> outputGeometry;
    bool markerRasters=false; // legacy opt-in shared geometry, sparse alternate paint
    bool zeroWidthMarkers=false; // projected reading geometry with original source offsets
};
// Capture on the document owner's thread; worker receives only value data.
LayoutInput captureLayout(const QTextDocument &doc);
// Internal, lossless row raster cache; not a persisted file format.
QByteArray packRowImage(const QImage &image,bool compact=true);
QByteArray packLayoutRowImage(const QImage &image,bool compact=true,bool crop=true);
struct Row {
    int offset=0,length=0;
    double y=0,height=0,enterX=0;
    bool blank=false,enter=false;
    int rasterHeight=0;
    QByteArray raster;
    double naturalHeight=0; // exact QTextLine height before paragraph spacing
    bool markerPaint=false;
    QByteArray hiddenRaster;
    QString markerLabels; // bounded non-layout annotation, not part of body ink
    const QByteArray &paintBytes(bool hide=false)const{return hide&&markerPaint?hiddenRaster:raster;}
    QImage image(int width,bool hide=false) const;
    QImage textureImage(int width,QPoint &origin,bool hide=false) const;
};
struct BlockSpan { int first=0,count=0;double y=0,height=0; };
// Deterministic bounded CPU/workload policy. Includes the caller worker;
// additional async lanes never exceed lanes-1.
struct RasterPolicy {int lanes=1,batchBlocks=32;};
RasterPolicy chooseRasterPolicy(int blocks,unsigned logicalCpus,int laneLimit=4);
// Immutable decoded CPU images may be shared by both windows. GPU textures
// remain owned by their respective scene graphs.
struct PreparedRow {int row=0;QPoint origin;QImage image;};
struct Snapshot {
    int width=960,height=540,margin=60,marginRight=60;
    double end=0,contentEnd=0,maxRasterHeight=0;
    // Row.y remains a content coordinate; playback position is scroll distance.
    double leadY() const;
    double startY() const;
    double clipTop() const;
    double clipBottom() const;
    double endY() const;
    double shiftAt(double position) const{return startY()-position;}
    double readingY(double position) const{return position+(leadY()-startY());}
    double scrollForContentY(double y) const{return y+(startY()-leadY());}
    double rowScrollFor(int offset) const;
    std::pair<int,int> viewportRange(double position,double prefetch=150) const;
    double scrollEnd(double totalContentHeight) const;
    quint64 generation=0;
    qsizetype compressedBytes=0,rawBytes=0;
    int reusedBlocks=0,compactRows=0,rawRows=0,parallelBatches=0,geometryReuseBlocks=0,croppedRows=0;
    int parallelLanes=1,parallelBatchBlocks=0,planReuseBlocks=0;
    bool compactRaster=true,croppedRaster=true,rasterComplete=true;
    LayoutInput input;
    QVector<BlockSpan> spans;
    QVector<Row> rows;
    QImage enterImage;
    QVector<PreparedRow> preparedRows,preparedHiddenRows;
    qsizetype markerBytes=0;
    qsizetype preparedBytes=0;
    double preparationMs=0,priorityGeometryMs=0,priorityRasterMs=0;
    const PreparedRow *preparedTexture(int row,bool hide=false) const;
    int anchorAt(double y) const;
    double positionFor(int offset) const;
    // Marker navigation places the source row at startY, not leadY.
    std::optional<double> markerPositionFor(int offset) const;
    double rowHeightFor(int offset) const;
    double step(double y,int direction) const;
    std::pair<int,int> visibleRange(double top,double bottom) const;
    bool viewportReady(double position,double margin=150) const;
};
using SnapshotPtr=std::shared_ptr<const Snapshot>;
// Additional output-only paint cache; logical layout is never modified.
struct SharpViewport {
    SnapshotPtr source;
    int scale=1,first=0,last=0;
    bool hide=false;
    qsizetype bytes=0;
    QVector<PreparedRow> rows;
    const PreparedRow *find(int row)const;
};
using SharpViewportPtr=std::shared_ptr<const SharpViewport>;
int outputRasterScale(double logicalScale,double dpr);
SharpViewportPtr prepareSharpViewport(SnapshotPtr source,double position,int scale,bool hide,
    const std::atomic_bool *cancel=nullptr,qsizetype byteLimit=32ll*1024*1024);

SnapshotPtr prepareViewportTextures(SnapshotPtr snapshot,double position,const std::atomic_bool *cancel=nullptr,qsizetype byteLimit=16ll*1024*1024);
struct LayoutCancelled:std::runtime_error { LayoutCancelled():std::runtime_error("layout cancelled"){} };
SnapshotPtr buildLayout(LayoutInput input,quint64 generation,int width=960,int height=540,int margin=60,SnapshotPtr previous={},const std::atomic_bool *cancel=nullptr,bool compactRaster=true,bool parallelRaster=true,bool croppedRaster=true,bool rasterizeRows=true,int laneLimit=4);
SnapshotPtr buildLayout(const QTextDocument &doc,quint64 generation,int width=960,int height=540,int margin=60);

// Geometry plans carry exact row metrics, never renderable incomplete snapshots.
// Batches are owned by a single immutable plan; assembly is single-owner.
SnapshotPtr buildLayoutGeometry(LayoutInput input,quint64 generation,int width=960,int height=540,int margin=60,const std::atomic_bool *cancel=nullptr);
// Returns null unless only foreground brush values differ, with exactly the
// same text, geometry attributes and format run boundaries.
SnapshotPtr reuseForegroundGeometry(const LayoutInput &input,quint64 generation,SnapshotPtr previous,int width=960,int height=540,int margin=60,const std::atomic_bool *cancel=nullptr);
std::pair<int,int> priorityBlockRange(const Snapshot &geometry,double position,double prefetch=540);
struct RasterBatch {
    SnapshotPtr geometry;
    int firstBlock=0,blockCount=0;
    QVector<QByteArray> rasters;
    QHash<int,QByteArray> hiddenRasters; // batch-local row index, marker rows only
};
RasterBatch rasterizeBlocks(SnapshotPtr geometry,int firstBlock,int blockCount,const std::atomic_bool *cancel=nullptr);
class RasterAssembly {
public:
    explicit RasterAssembly(SnapshotPtr geometry);
    void add(RasterBatch batch);
    int readyBlocks() const{return readyBlocks_;}
    bool blockReady(int i) const{return i>=0&&i<ready_.size()&&ready_[i];}
    SnapshotPtr view() const;
    void countParallelBatch(int actualLanes,int batchBlocks){if(work_&&actualLanes>1){++work_->parallelBatches;work_->parallelLanes=std::max(work_->parallelLanes,actualLanes);work_->parallelBatchBlocks=batchBlocks;}}
    bool complete() const{return work_&&readyBlocks_==ready_.size();}
    SnapshotPtr finish();
private:
    SnapshotPtr geometry_;
    std::shared_ptr<Snapshot> work_;
    QVector<quint8> ready_;
    int readyBlocks_=0;
};
struct TextEdit {int at,removed,added;};
int mapOffset(int offset,const QVector<TextEdit> &edits);
double remapPosition(const Snapshot &old,const Snapshot &next,double current,const QVector<TextEdit> &edits);
}
