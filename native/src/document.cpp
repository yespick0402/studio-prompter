#include "document.hpp"
#include <QTextBlock>
#include <QVariant>
#include <algorithm>
#include <cmath>
#include <functional>

namespace prompter {
static void eachBlock(QTextDocument &doc,const QTextCursor &cursor,const std::function<void(QTextBlock)> &fn) {
    const int lo=cursor.hasSelection()?cursor.selectionStart():0;
    const int hi=cursor.hasSelection()?cursor.selectionEnd():doc.characterCount();
    const bool all=!cursor.hasSelection() || (lo==0 && hi==doc.characterCount()-1);
    for(QTextBlock b=doc.findBlock(lo);b.isValid();b=b.next()){
        if(!all && b.position()>=hi) break;
        fn(b);
    }
}
void applyCharacter(QTextDocument &doc,QTextCursor cursor,const QTextCharFormat &patch){
    const bool all=!cursor.hasSelection() || (cursor.selectionStart()==0 && cursor.selectionEnd()==doc.characterCount()-1);
    if(all) cursor.select(QTextCursor::Document);
    cursor.beginEditBlock();
    cursor.mergeCharFormat(patch);
    if(all) {
        QTextCharFormat defaults;
        defaults.setFont(doc.defaultFont());
        defaults.merge(patch);
        doc.setDefaultFont(defaults.font());
        // Preserve formatting of empty paragraphs and newly typed text.
        for(auto b=doc.begin();b.isValid();b=b.next()){
            QTextCursor bc(b); bc.mergeBlockCharFormat(patch);
        }
    }
    cursor.endEditBlock();
}
void applyRowFactor(QTextDocument &doc,QTextCursor cursor,double value){
    if(!std::isfinite(value))return;
    value=std::clamp(value,0.5,5.0);
    cursor.beginEditBlock();
    eachBlock(doc,cursor,[&](QTextBlock b){ QTextBlockFormat f; f.setProperty(RowFactor,value);f.setLineHeight(value*100,QTextBlockFormat::ProportionalHeight);QTextCursor(b).mergeBlockFormat(f); });
    cursor.endEditBlock();
}
void applyAlignment(QTextDocument &doc,QTextCursor cursor,Qt::Alignment value){
    cursor.beginEditBlock();
    eachBlock(doc,cursor,[&](QTextBlock b){QTextBlockFormat f;f.setAlignment(value);QTextCursor(b).mergeBlockFormat(f);});
    cursor.endEditBlock();
}
namespace {constexpr char GlobalBlankKey[]="prompterGlobalBlankFactor";}
double blankFactor(const QTextDocument &doc){
    bool ok=false;const double v=doc.property(GlobalBlankKey).toDouble(&ok);
    return ok&&std::isfinite(v)?std::clamp(v,0.0,10.0):DefaultBlankFactor;
}
bool setBlankFactor(QTextDocument &doc,double value){
    if(!std::isfinite(value))return false;
    value=std::clamp(value,0.0,10.0);
    if(value==blankFactor(doc))return false;
    // Document-wide setting survives new paragraphs and setPlainText.
    // Caller schedules a new layout revision.
    doc.setProperty(GlobalBlankKey,QVariant(value));return true;
}
double rowFactor(const QTextBlock &b){auto f=b.blockFormat();return f.hasProperty(RowFactor)?f.doubleProperty(RowFactor):DefaultRowFactor;}
QString decodeSearchField(const QString &value){
    QString out;out.reserve(value.size());
    for(qsizetype i=0;i<value.size();++i){
        if(value[i]==QLatin1Char('\\')&&i+1<value.size()){
            if(value[i+1]==QLatin1Char('n')){out+=QLatin1Char('\n');++i;continue;}
            if(value[i+1]==QLatin1Char('\\')){out+=QLatin1Char('\\');++i;continue;}
        }
        out+=value[i];
    }
    return out;
}
QVector<LiteralMatch> findLiteralMatches(const QTextDocument &doc,const QString &needle,Qt::CaseSensitivity sensitivity){
    QVector<LiteralMatch> matches;
    if(needle.isEmpty()||needle.size()>1000000||doc.characterCount()>1000001)return matches;
    QString raw=doc.toRawText();
    raw.replace(QChar(QChar::ParagraphSeparator),QLatin1Char('\n'));
    raw.replace(QChar(QChar::LineSeparator),QLatin1Char('\n'));
    for(qsizetype at=0;;){
        const auto found=raw.indexOf(needle,at,sensitivity);
        if(found<0)break;
        matches.append(LiteralMatch{int(found),int(needle.size())});at=found+needle.size();
    }
    return matches;
}
int replaceLiteralMatches(QTextDocument &doc,const QString &needle,const QString &replacement,Qt::CaseSensitivity sensitivity,int onlyStart){
    if(doc.characterCount()>1000001||replacement.size()>1000000)return -1;
    auto matches=findLiteralMatches(doc,needle,sensitivity);
    if(onlyStart>=0){
        const auto it=std::lower_bound(matches.cbegin(),matches.cend(),onlyStart,[](const LiteralMatch &a,int pos){return a.start<pos;});
        if(it==matches.cend()||it->start!=onlyStart)return 0;
        const auto selected=*it;matches={selected};
    }
    if(matches.isEmpty())return 0;
    // Avoid an unbounded synchronous GUI edit or expansion. All-or-nothing.
    const qint64 newLength=qint64(doc.characterCount()-1)+qint64(matches.size())*(qint64(replacement.size())-needle.size());
    if(matches.size()>10000||newLength>1000000||newLength<0)return -1;
    QTextCursor cursor(&doc);cursor.beginEditBlock();
    // Work backwards so every original match offset stays valid.
    for(auto it=matches.crbegin();it!=matches.crend();++it){
        cursor.setPosition(it->start);
        cursor.setPosition(it->start+1,QTextCursor::KeepAnchor);
        const auto firstFormat=cursor.charFormat();
        cursor.setPosition(it->start);cursor.setPosition(it->start+it->length,QTextCursor::KeepAnchor);
        if(replacement.isEmpty())cursor.removeSelectedText();
        else cursor.insertText(replacement,firstFormat);
    }
    cursor.endEditBlock();
    return int(matches.size());
}
}
