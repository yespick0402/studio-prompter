#pragma once
#include "layout.hpp"
#include <QQuickItem>

namespace prompter {
class Surface final : public QQuickItem {
public:
    explicit Surface(QQuickItem *parent=nullptr);
    void setSnapshot(SnapshotPtr value);
    void setPosition(double value);
    void setOptions(bool enter,bool lead,bool flipX=false,bool flipY=false);
    quint64 renderedGeneration() const {return renderedGeneration_.load(std::memory_order_acquire);}
    quint64 renderSerial() const {return renderSerial_.load(std::memory_order_acquire);}
    int renderedRows() const {return renderedRows_.load(std::memory_order_acquire);}
    int renderedMarks() const {return renderedMarks_.load(std::memory_order_acquire);}
protected:
    QSGNode *updatePaintNode(QSGNode *old,UpdatePaintNodeData *) override;
    void geometryChange(const QRectF &now,const QRectF &before) override;
private:
    std::atomic<quint64> renderedGeneration_{0},renderSerial_{0};
    std::atomic<int> renderedRows_{0},renderedMarks_{0};
    SnapshotPtr snapshot_;
    double position_=0;
    bool enter_=false,lead_=true,flipX_=false,flipY_=false;
};
}
