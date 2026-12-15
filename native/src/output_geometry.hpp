#pragma once
#include <QJsonObject>
#include <QString>
#include <optional>

namespace prompter::output {
// Reference coordinates only. Percentages are integer basis points;
// thickness is integer half-pixels. No monitor or transient state.
struct Geometry {
    static constexpr int Width=960;
    int canvasHeight=540;
    int marginLeft=625,marginRight=625,marginTop=0,marginBottom=0;
    int leadPosition=5000;
    bool leadVisible=true;
    QString leadColor=QStringLiteral("#FFD94841");
    int leadOpacity=100,leadThicknessHalfPx=3;
    QString startMode=QStringLiteral("lead");
    int startPosition=5000;
    QString endMode=QStringLiteral("lead");
    bool valid()const;
    QJsonObject json()const;
    static std::optional<Geometry> fromJson(const QJsonObject &o);
    static std::optional<int> heightForRatio(int width,int height);
    static int marginPixels(int dimension,int basisPoints);
};
}
