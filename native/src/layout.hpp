#pragma once
#include <QImage>
#include <QTextDocument>
#include <QVector>
#include <memory>

namespace prompter {
struct Row {
    int offset=0, length=0;
    double y=0, height=0, enterX=0;
    bool blank=false, enter=false;
    QImage image;
};
struct Snapshot {
    int width=960,height=540;
    double end=0;
    quint64 generation=0;
    QVector<Row> rows;
    QImage enterImage;
    int anchorAt(double y) const;
    double positionFor(int offset) const;
    double step(double y,int direction) const;
};
using SnapshotPtr=std::shared_ptr<const Snapshot>;
// Initial engine lab uses cached raster rows, bounded to 256 MiB. No HTML or browser.
SnapshotPtr buildLayout(const QTextDocument &doc,quint64 generation,int width=960,int height=540,int margin=60);
}
