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
protected:
    QSGNode *updatePaintNode(QSGNode *old,UpdatePaintNodeData *) override;
    void geometryChange(const QRectF &now,const QRectF &before) override;
private:
    SnapshotPtr snapshot_;
    double position_=0;
    bool enter_=false,lead_=true,flipX_=false,flipY_=false;
};
}
