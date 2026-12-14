#include "document.hpp"
#include <QTextBlock>
#include <QVariant>
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace prompter {
namespace {
// Use Qt's own native undo stack, so document-wide defaults and fragment
// changes travel together through keyboard, toolbar and context-menu undo.
// The document owns each undo item; these items never edit its text.
struct WholeFormatDefaults {
    QFont font;
    QTextCharFormat firstBlock;
};
WholeFormatDefaults wholeDefaults(const QTextDocument &doc){
    return {doc.defaultFont(),doc.begin().charFormat()};
}
bool sameDefaults(const WholeFormatDefaults &a,const WholeFormatDefaults &b){
    return a.font==b.font&&a.font.resolveMask()==b.font.resolveMask()&&a.firstBlock==b.firstBlock;
}
class WholeFormatUndo final : public QAbstractUndoItem {
public:
    WholeFormatUndo(QTextDocument &doc,WholeFormatDefaults before,WholeFormatDefaults after)
        : doc_(doc),before_(std::move(before)),after_(std::move(after)){}
    void undo() override {restore(before_);}
    void redo() override {restore(after_);}
private:
    void restore(const WholeFormatDefaults &state){
        // Qt stores the initial paragraph's character format separately
        // (position -1). Unlike normal fragments, it has no ordinary
        // CharFormatChanged undo record. Restore it explicitly. Qt invokes
        // custom items with native recording disabled inside an edit block.
        if(doc_.defaultFont()!=state.font||doc_.defaultFont().resolveMask()!=state.font.resolveMask())
            doc_.setDefaultFont(state.font);
        if(doc_.begin().charFormat()!=state.firstBlock)
            QTextCursor(doc_.begin()).setBlockCharFormat(state.firstBlock);
    }
    QTextDocument &doc_; WholeFormatDefaults before_,after_;
};
constexpr char GlobalBlankKey[]="prompterGlobalBlankFactor";
class BlankFactorUndo final : public QAbstractUndoItem {
public:
    BlankFactorUndo(QTextDocument &doc,QVariant before,QVariant after)
        : doc_(doc),before_(std::move(before)),after_(std::move(after)){}
    void undo() override {doc_.setProperty(GlobalBlankKey,before_);}
    void redo() override {doc_.setProperty(GlobalBlankKey,after_);}
private:
    QTextDocument &doc_; QVariant before_,after_;
};
}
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
    // Snapshot only the two values outside Qt's ordinary fragment history.
    // Capture before any mutation, including initial paragraph merges.
    const auto before=all?wholeDefaults(doc):WholeFormatDefaults{};
    if(all) cursor.select(QTextCursor::Document);
    cursor.beginEditBlock();
    cursor.mergeCharFormat(patch);
    if(all) {
        QTextCharFormat defaults;
        defaults.setFont(before.font);
        defaults.merge(patch);
        const auto font=defaults.font();
        if(before.font!=font||before.font.resolveMask()!=font.resolveMask())doc.setDefaultFont(font);
        // Preserve formatting of empty paragraphs and newly typed text.
        for(auto b=doc.begin();b.isValid();b=b.next()){
            QTextCursor bc(b); bc.mergeBlockCharFormat(patch);
        }
        const auto after=wholeDefaults(doc);
        // Append last: undo restores these special values before native
        // fragments, redo restores them after native fragments.
        if(doc.isUndoRedoEnabled()&&!sameDefaults(before,after))
            doc.appendUndoItem(new WholeFormatUndo(doc,before,after));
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
double blankFactor(const QTextDocument &doc){
    bool ok=false;const double v=doc.property(GlobalBlankKey).toDouble(&ok);
    return ok&&std::isfinite(v)?std::clamp(v,0.0,10.0):DefaultBlankFactor;
}
bool setBlankFactor(QTextDocument &doc,double value){
    if(!std::isfinite(value))return false;
    value=std::clamp(value,0.0,10.0);
    if(value==blankFactor(doc))return false;
    // Preserve the document-wide property across paragraphs/setPlainText.
    // The native edit block emits contentsChanged for apply/undo/redo,
    // allowing the existing layout revision path to run without text edits.
    const auto before=doc.property(GlobalBlankKey);const QVariant after(value);
    QTextCursor cursor(&doc);cursor.beginEditBlock();
    doc.setProperty(GlobalBlankKey,after);
    if(doc.isUndoRedoEnabled())doc.appendUndoItem(new BlankFactorUndo(doc,before,after));
    cursor.endEditBlock();
    return true;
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
QVector<LiteralMatch> findLiteralMatches(const QTextDocument &doc,const QString &needle,Qt::CaseSensitivity sensitivity,bool ignoreLineBreaks){
    QVector<LiteralMatch> matches;
    if(needle.isEmpty()||needle.size()>1000000||doc.characterCount()>1000001)return matches;
    QString raw=doc.toRawText();
    raw.replace(QChar(QChar::ParagraphSeparator),QLatin1Char('\n'));
    raw.replace(QChar(QChar::LineSeparator),QLatin1Char('\n'));
    // Explicit newline queries retain exact matching, even with the
    // default ignore option enabled. No whitespace other than LF is removed.
    const bool bridge=ignoreLineBreaks&&!needle.contains(QLatin1Char('\n'))&&raw.contains(QLatin1Char('\n'));
    QVector<int> original;
    QString searchable;
    if(bridge){
        searchable.reserve(raw.size());original.reserve(raw.size());
        for(qsizetype i=0;i<raw.size();++i){
            if(raw[i]==QLatin1Char('\n'))continue;
            searchable+=raw[i];original.append(int(i));
        }
    }else searchable=std::move(raw);
    for(qsizetype at=0;;){
        const auto found=searchable.indexOf(needle,at,sensitivity);
        if(found<0)break;
        const int start=bridge?original[found]:int(found);
        const int end=bridge?original[found+needle.size()-1]+1:int(found+needle.size());
        matches.append(LiteralMatch{start,end-start});at=found+needle.size();
    }
    return matches;
}
int replaceLiteralMatches(QTextDocument &doc,const QString &needle,const QString &replacement,Qt::CaseSensitivity sensitivity,int onlyStart,bool ignoreLineBreaks){
    if(doc.characterCount()>1000001||replacement.size()>1000000)return -1;
    auto matches=findLiteralMatches(doc,needle,sensitivity,ignoreLineBreaks);
    if(onlyStart>=0){
        const auto it=std::lower_bound(matches.cbegin(),matches.cend(),onlyStart,[](const LiteralMatch &a,int pos){return a.start<pos;});
        if(it==matches.cend()||it->start!=onlyStart)return 0;
        const auto selected=*it;matches={selected};
    }
    if(matches.isEmpty())return 0;
    // Avoid an unbounded synchronous GUI edit or expansion. All-or-nothing.
    // A search may bridge one or more line breaks. Never silently remove
    // them on replace: explicit newline syntax is required for such edits.
    qint64 newLength=doc.characterCount()-1;
    for(const auto &match:matches){
        if(match.length!=needle.size())return -2;
        newLength+=qint64(replacement.size())-match.length;
    }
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
