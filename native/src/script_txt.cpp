#include "script_txt.hpp"
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>
#include <QStringList>
#include <QStringDecoder>
#include <cmath>
#include <algorithm>

namespace prompter::txt {
namespace {
const QString Marker=QStringLiteral("\n\n--- [STUDIO_PROMPTER_V2_METADATA] ---\n");
const QString End=QStringLiteral("\n--- [STUDIO_PROMPTER_V2_END] ---");
const QString Compact=QStringLiteral("\n\n--- [프롬프터 설정값] ---\n");
const QString Old=QStringLiteral("\n\n=== [STUDIO_PROMPTER_PROJECT_SETTINGS_DO_NOT_EDIT_BELOW] ===\n");
bool validUnicode(const QString &s){
    for(qsizetype i=0;i<s.size();++i){
        const auto c=s.at(i);
        if(c.isHighSurrogate()){if(++i>=s.size()||!s.at(i).isLowSurrogate())return false;}
        else if(c.isLowSurrogate())return false;
    }
    return true;
}
QString normalize(QString s){s.replace(QStringLiteral("\r\n"),QStringLiteral("\n"));s.replace(u'\r',u'\n');return s;}
bool bodyValid(const QString &s){
    if(s.size()>MaxTextUnits||!validUnicode(s)||s.startsWith(QChar(0xfeff)))return false;
    for(const auto c:s){
        const auto u=c.unicode();
        if((u<32&&u!=9&&u!=10)||u==0x7f||u==0x2028||u==0x2029||u==0xfffc)return false;
    }
    return true;
}
bool readUnicode(const QByteArray &in,QString &out){
    if(in.size()>MaxFileBytes)return false;
    if(in.startsWith(QByteArray::fromHex("fffe0000"))||in.startsWith(QByteArray::fromHex("0000feff")))return false;
    if(in.startsWith(QByteArray::fromHex("fffe"))||in.startsWith(QByteArray::fromHex("feff"))){
        const bool le=static_cast<unsigned char>(in.at(0))==0xff;
        if((in.size()-2)%2!=0)return false;
        out.reserve((in.size()-2)/2);
        for(qsizetype i=2;i<in.size();i+=2){
            const auto a=static_cast<unsigned char>(in.at(i)),b=static_cast<unsigned char>(in.at(i+1));
            out.append(QChar(static_cast<ushort>(le?(a|(b<<8)):(b|(a<<8)))));
        }
    }else{
        const auto data=in.startsWith(QByteArray::fromHex("efbbbf"))?in.mid(3):in;
        QStringDecoder decoder(QStringDecoder::Utf8,QStringConverter::Flag::ConvertInitialBom);
        out=decoder(data);
        if(decoder.hasError()||out.toUtf8()!=data)return false;
    }
    if(!validUnicode(out))return false;
    out=normalize(out);return true;
}
QString hash(const QString &s){return QString::fromLatin1(QCryptographicHash::hash(s.toUtf8(),QCryptographicHash::Sha256).toHex());}
bool hexString(const QJsonValue &v,int n,bool lower=false){
    if(!v.isString())return false;
    const auto s=v.toString();if(s.size()!=n)return false;
    for(auto c:s){const auto u=c.unicode();if(!((u>='0'&&u<='9')||(u>='a'&&u<='f')||(!lower&&u>='A'&&u<='F')))return false;}
    return true;
}
bool number(const QJsonValue &v,double lo,double hi,bool integer=false){
    if(!v.isDouble())return false;
    const auto x=v.toDouble();
    return std::isfinite(x)&&x>=lo&&x<=hi&&(!integer||std::floor(x)==x);
}
bool oneOf(const QJsonValue &v,std::initializer_list<const char *> options){
    if(!v.isString())return false;
    for(auto s:options)if(v.toString()==QLatin1String(s))return true;
    return false;
}
bool color(const QJsonValue &v,bool nullable=true,bool opaque=false){
    if(v.isNull())return nullable;
    if(!v.isString())return false;
    auto s=v.toString();
    return s.size()==9&&s.startsWith(u'#')&&hexString(QJsonValue(s.mid(1)),8)&&(!opaque||s.mid(1,2).toUpper()==QStringLiteral("FF"));
}
bool keys(const QJsonObject &o,std::initializer_list<const char *> allowed){
    for(auto it=o.begin();it!=o.end();++it){
        bool found=false;for(auto k:allowed)if(it.key()==QLatin1String(k)){found=true;break;}
        if(!found)return false;
    }
    return true;
}
bool style(const QJsonObject &o,bool complete=false){
    if(!keys(o,{"fontFamilies","fontSize","sizeUnit","weight","spacing","spacingType","italic","underline","strike","foreground","highlight"}))return false;
    if(complete&&o.size()!=11)return false;
    if(o.contains("fontFamilies")){
        const auto v=o.value("fontFamilies");if(!v.isArray())return false;
        const auto a=v.toArray();if(a.isEmpty()||a.size()>16)return false;
        for(auto x:a){if(!x.isString())return false;auto s=x.toString();if(s.isEmpty()||s.size()>256||!validUnicode(s)||s.contains(u'\n')||s.contains(u'\r')||s.contains(QChar(0)))return false;}
    }
    if(o.contains("fontSize")!=o.contains("sizeUnit"))return false;
    if(o.contains("fontSize")){
        const auto unit=o.value("sizeUnit");
        if(!oneOf(unit,{"px","pt"}))return false;
        if(!number(o.value("fontSize"),unit.toString()=="px"?12:9,unit.toString()=="px"?160:120,unit.toString()=="px"))return false;
    }
    if(o.contains("weight")&&!number(o.value("weight"),100,900,true))return false;
    if(o.contains("spacing")!=o.contains("spacingType"))return false;
    if(o.contains("spacing")){
        const auto type=o.value("spacingType");
        if(!oneOf(type,{"absolute","percentage"})||!number(o.value("spacing"),type.toString()=="absolute"?-10:0,type.toString()=="absolute"?40:400))return false;
    }
    for(auto k:{"italic","underline","strike"})if(o.contains(k)&&!o.value(k).isBool())return false;
    for(auto k:{"foreground","highlight"})if(o.contains(k)&&!color(o.value(k)))return false;
    return true;
}
bool align(const QJsonValue &v){return oneOf(v,{"left","center","right"});}
bool settingsValid(const QJsonObject &o){
    return o.size()==5&&keys(o,{"defaultStyle","rowFactor","blankFactor","alignment","background"})&&
        o.value("defaultStyle").isObject()&&style(o.value("defaultStyle").toObject(),true)&&
        number(o.value("rowFactor"),.5,5)&&number(o.value("blankFactor"),0,10)&&align(o.value("alignment"))&&color(o.value("background"),false,true);
}
bool paragraphStyle(const QJsonObject &o){
    return !o.isEmpty()&&keys(o,{"rowFactor","alignment","initialStyle"})&&
        (!o.contains("rowFactor")||number(o.value("rowFactor"),.5,5))&&
        (!o.contains("alignment")||align(o.value("alignment")))&&
        (!o.contains("initialStyle")||(o.value("initialStyle").isObject()&&style(o.value("initialStyle").toObject())));
}
bool boundary(const QString &s,int p){return p==0||p==s.size()||!s.at(p).isLowSurrogate();}
bool rangesValid(const Script &s,int storedLength,bool checkBody){
    if(s.characterRuns.size()>storedLength||s.paragraphs.size()>storedLength+1)return false;
    int last=0;
    for(const auto &r:s.characterRuns){
        if(r.start<last||r.length<=0||r.start>storedLength||r.length>storedLength-r.start||r.style.isEmpty()||!style(r.style))return false;
        const int end=r.start+r.length;
        if(checkBody){
            if(!boundary(s.text,r.start)||!boundary(s.text,end))return false;
            for(int i=r.start;i<end;++i)if(s.text.at(i)==u'\n')return false;
        }
        last=end;
    }
    const int count=checkBody?int(s.text.count(u'\n'))+1:storedLength+1;
    int prior=-1;
    for(const auto &p:s.paragraphs){
        if(p.index<=prior||p.index>=count||!paragraphStyle(p.style))return false;
        prior=p.index;
    }
    return true;
}
// Reject duplicate decoded keys before QJsonDocument can collapse them.
// Also bound depth before the Qt parser. Qt performs final number/JSON syntax validation.
class JsonGuard {
    const QString &s;qsizetype p=0;qsizetype tokens=0;
    void ws(){while(p<s.size()&&(s.at(p)==u' '||s.at(p)==u'\t'||s.at(p)==u'\n'||s.at(p)==u'\r'))++p;}
    bool take(QChar c){ws();if(p<s.size()&&s.at(p)==c){++p;return true;}return false;}
    bool str(QString *decoded=nullptr){
        ws();if(p>=s.size()||s.at(p)!=u'"')return false;
        const auto start=p++;
        while(p<s.size()){
            const auto c=s.at(p++);
            if(c==u'"'){
                if(decoded){
                    if(p-start>2048)return false;
                    QJsonParseError e;
                    const auto d=QJsonDocument::fromJson((QStringLiteral("[")+s.mid(start,p-start)+QStringLiteral("]")).toUtf8(),&e);
                    if(e.error!=QJsonParseError::NoError||!d.isArray()||!d.array().at(0).isString())return false;
                    *decoded=d.array().at(0).toString();
                }
                return true;
            }
            if(c.unicode()<32)return false;
            if(c==u'\\'){if(p>=s.size())return false;++p;}
        }
        return false;
    }
    bool value(int depth){
        if(depth>32||++tokens>12000000)return false;
        ws();if(p>=s.size())return false;
        if(s.at(p)==u'{'){
            ++p;if(take(u'}'))return true;QSet<QString> seen;
            do{
                QString k;if(!str(&k)||seen.contains(k)||seen.size()>=64||!take(u':'))return false;
                seen.insert(k);if(!value(depth+1))return false;
                if(take(u'}'))return true;
            }while(take(u','));
            return false;
        }
        if(s.at(p)==u'['){
            ++p;if(take(u']'))return true;int count=0;
            do{if(++count>MaxTextUnits+1||!value(depth+1))return false;if(take(u']'))return true;}while(take(u','));
            return false;
        }
        if(s.at(p)==u'"')return str();
        const auto start=p;
        while(p<s.size()&&!QStringLiteral(",]} \t\r\n").contains(s.at(p)))++p;
        return p>start;
    }
public:
    explicit JsonGuard(const QString &text):s(text){}
    bool run(){ws();if(p>=s.size()||s.at(p)!=u'{'||!value(0))return false;ws();return p==s.size();}
};
DecodeResult failure(const QString &why){DecodeResult d;d.diagnostic=why;return d;}
DecodeResult plain(const QString &s){if(!bodyValid(s))return failure(QStringLiteral("unsupported text or document limit"));DecodeResult d;d.kind=Kind::Plain;d.script.text=s;return d;}
bool looksLikeMetadata(const QString &s,qsizetype pos,const QString &marker){
    const auto start=pos+marker.size();
    auto p=start;while(p<s.size()&&s.at(p).isSpace())++p;
    return p==s.size()||s.at(p)==u'{'||s.at(p)==u'['||s.indexOf(End,start)>=0;
}
DecodeResult native(const QString &body,const QString &json){
    if(!bodyValid(body))return failure(QStringLiteral("unsupported text or document limit"));
    if(!JsonGuard(json).run())return failure(QStringLiteral("invalid JSON, duplicate keys or metadata limit"));
    QJsonParseError error;const auto doc=QJsonDocument::fromJson(json.toUtf8(),&error);
    if(error.error!=QJsonParseError::NoError||!doc.isObject())return failure(QStringLiteral("invalid metadata JSON"));
    const auto o=doc.object();
    if(o.size()!=7||!keys(o,{"format","version","textUtf16Length","textSha256","settings","characterRuns","paragraphs"})||
        o.value("format")!=QJsonValue(QStringLiteral("studio-prompter-script"))||
        !number(o.value("version"),1,1,true)||!number(o.value("textUtf16Length"),0,MaxTextUnits,true)||
        !hexString(o.value("textSha256"),64,true)||!o.value("settings").isObject()||
        !settingsValid(o.value("settings").toObject())||!o.value("characterRuns").isArray()||!o.value("paragraphs").isArray())
        return failure(QStringLiteral("unknown version or invalid schema"));
    const int n=o.value("textUtf16Length").toInt();
    const bool same=n==body.size()&&o.value("textSha256").toString()==hash(body);
    Script s;s.text=body;s.settings=o.value("settings").toObject();
    const auto runs=o.value("characterRuns").toArray(),paras=o.value("paragraphs").toArray();
    if(runs.size()>n||paras.size()>n+1)return failure(QStringLiteral("metadata count exceeds document"));
    for(auto v:runs){
        if(!v.isObject())return failure(QStringLiteral("invalid run"));
        const auto x=v.toObject();
        if(x.size()!=3||!keys(x,{"start","length","style"})||!number(x.value("start"),0,n,true)||!number(x.value("length"),1,n,true)||!x.value("style").isObject())return failure(QStringLiteral("invalid run"));
        s.characterRuns.append(CharacterRun{x.value("start").toInt(),x.value("length").toInt(),x.value("style").toObject()});
    }
    for(auto v:paras){
        if(!v.isObject())return failure(QStringLiteral("invalid paragraph"));
        const auto x=v.toObject();
        if(x.size()!=2||!keys(x,{"index","style"})||!number(x.value("index"),0,n,true)||!x.value("style").isObject())return failure(QStringLiteral("invalid paragraph"));
        s.paragraphs.append(Paragraph{x.value("index").toInt(),x.value("style").toObject()});
    }
    if(!rangesValid(s,n,same))return failure(QStringLiteral("invalid style or positional range"));
    DecodeResult d;d.kind=same?Kind::Native:Kind::EditedBody;
    if(!same){s.characterRuns.clear();s.paragraphs.clear();d.diagnostic=QStringLiteral("body changed; positional styles discarded; validated global settings retained");}
    d.script=std::move(s);return d;
}
// Legacy settings are untrusted values. CSS length conversion is provisional:
// native reference width / legacy canvas width. Never silently clamp.
bool legacyScalar(const QJsonValue &v,double &x){
    if(v.isDouble())x=v.toDouble();
    else if(v.isString()){
        const auto t=v.toString().trimmed();
        if(t.isEmpty()||t.size()>64)return false;
        bool ok=false;x=t.toDouble(&ok);if(!ok)return false;
    }else return false;
    return std::isfinite(x);
}
bool legacyFamilies(const QJsonValue &v,QJsonArray &out){
    if(!v.isString())return false;
    const auto s=v.toString();if(s.size()>4096||!validUnicode(s))return false;
    QString part;QChar quote;bool closed=false;
    auto emitPart=[&](){
        const auto name=part.trimmed();
        if(name.isEmpty()||name.size()>256||out.size()>=16)return false;
        out.append(name);part.clear();closed=false;return true;
    };
    for(auto ch:s){
        if(ch.unicode()<32||ch==u'\\'||ch==u'<'||ch==u'>'||ch==u'('||ch==u')'||ch==u';')return false;
        if(!quote.isNull()){
            if(ch==quote){quote=QChar();closed=true;}else part+=ch;
        }else if(ch==u','){if(!emitPart())return false;}
        else if(ch==u'\''||ch==u'"'){if(closed||!part.trimmed().isEmpty())return false;quote=ch;}
        else {if(closed&&!ch.isSpace())return false;part+=ch;}
    }
    return quote.isNull()&&emitPart();
}
QString legacyColor(const QJsonValue &v){
    if(!v.isString())return {};
    auto s=v.toString().trimmed();
    if(!s.startsWith(u'#'))return {};
    s=s.mid(1);
    if(s.size()==3&&hexString(QJsonValue(s),3)){
        QString full;for(auto ch:s){full+=ch;full+=ch;}s=full;
    }
    if(!hexString(QJsonValue(s),6))return {};
    return QStringLiteral("#FF")+s.toUpper();
}
bool legacyAlign(const QJsonValue &v){return oneOf(v,{"left","center","right"});}
QJsonObject convertLegacySettings(const QJsonObject &c,QStringList &warnings){
    auto o=defaultSettings();auto f=o.value("defaultStyle").toObject();
    // Actual v1.2.7 defaultConfig, not the Qt laboratory defaults.
    f.insert("fontFamilies",QJsonArray{QStringLiteral("Pretendard"),QStringLiteral("Malgun Gothic"),QStringLiteral("sans-serif")});
    f.insert("weight",700);
    double width=1920,height=1080;
    auto scalar=[&](const char *key,double fallback,double lo,double hi){
        if(!c.contains(key))return fallback;
        double v=0;if(legacyScalar(c.value(key),v)&&v>=lo&&v<=hi)return v;
        warnings.append(QStringLiteral("unsupported legacy value: ")+QLatin1String(key));return fallback;
    };
    width=scalar("canvasWidth",1920,1,16384);height=scalar("canvasHeight",1080,1,16384);
    if(std::abs(width/height-16.0/9.0)>0.001)warnings.append(QStringLiteral("legacy canvas aspect differs; geometry not imported"));
    const double scale=960.0/width;
    const double legacySize=scalar("fontSize",90,1,999),legacyTracking=scalar("letterSpacing",0,-100,100);
    const double px=std::round(legacySize*scale);
    if(px>=12&&px<=160){
        f.insert("fontSize",px);
        if(std::abs(px-legacySize*scale)>1e-9)warnings.append(QStringLiteral("legacy fontSize rounded to native integer pixels"));
    }else warnings.append(QStringLiteral("legacy fontSize outside native range; default used"));
    const double tracking=legacyTracking*scale;
    if(tracking>=-10&&tracking<=40)f.insert("spacing",tracking);
    else warnings.append(QStringLiteral("legacy letterSpacing outside native range; default used"));
    f.insert("weight",scalar("fontWeight",700,100,900));
    if(std::floor(f.value("weight").toDouble())!=f.value("weight").toDouble()){
        f.insert("weight",700);warnings.append(QStringLiteral("legacy fontWeight not integral; default used"));
    }
    if(c.contains("fontFamily")){
        QJsonArray families;
        if(legacyFamilies(c.value("fontFamily"),families))f.insert("fontFamilies",families);
        else warnings.append(QStringLiteral("unsupported legacy fontFamily; default used"));
    }
    if(c.contains("textColor")){
        const auto color=legacyColor(c.value("textColor"));
        if(color.isEmpty())warnings.append(QStringLiteral("unsupported legacy textColor; default used"));else f.insert("foreground",color);
    }
    if(c.contains("bgColor")){
        const auto color=legacyColor(c.value("bgColor"));
        if(color.isEmpty())warnings.append(QStringLiteral("unsupported legacy bgColor; default used"));else o.insert("background",color);
    }
    o.insert("rowFactor",scalar("lineHeight",1.5,.5,5));
    o.insert("blankFactor",scalar("paraGap",.3,0,10));
    if(c.contains("textAlign")){
        if(legacyAlign(c.value("textAlign")))o.insert("alignment",c.value("textAlign"));
        else warnings.append(QStringLiteral("unsupported legacy textAlign; default used"));
    }
    o.insert("defaultStyle",f);
    // Device state, shortcuts and future portable output settings are not applied.
    QStringList ignored;
    for(auto i=c.begin();i!=c.end();++i){
        if(!keys(QJsonObject{{i.key(),QJsonValue()}},{"canvasWidth","canvasHeight","fontSize","letterSpacing","fontWeight","fontFamily","textColor","bgColor","lineHeight","paraGap","textAlign"}))ignored.append(i.key());
    }
    if(!ignored.isEmpty())warnings.append(QStringLiteral("legacy settings not imported: ")+ignored.join(QStringLiteral(", ")));
    warnings.append(QStringLiteral("legacy CSS-to-native geometry is approximate; output geometry not imported"));
    return o;
}

}
QString header(){return Marker;}
QString footer(){return End;}
QJsonObject defaultSettings(){
    QJsonObject f{{"fontFamilies",QJsonArray{QStringLiteral("sans-serif")}},{"fontSize",45},{"sizeUnit","px"},{"weight",400},{"spacing",0},{"spacingType","absolute"},{"italic",false},{"underline",false},{"strike",false},{"foreground","#FFFFFFFF"},{"highlight",QJsonValue(QJsonValue::Null)}};
    return {{"defaultStyle",f},{"rowFactor",1.5},{"blankFactor",.3},{"alignment","center"},{"background","#FF000000"}};
}
DecodeResult decode(const QByteArray &bytes,bool forcePlain){
    QString s;if(!readUnicode(bytes,s))return failure(QStringLiteral("invalid or unsupported encoding / file size"));
    if(forcePlain)return plain(s);
    // The last exact header is the only possible complete suffix: JSON strings
    // cannot contain literal LF and therefore cannot contain another header.
    const auto pos=s.lastIndexOf(Marker);
    if(pos>=0){
        auto e=s.size();if(s.endsWith(u'\n'))--e;
        const bool ended=e>=End.size()&&s.mid(e-End.size(),End.size())==End;
        if(ended){
            const auto start=pos+Marker.size(),end=e-End.size();
            if(end<start)return failure(QStringLiteral("truncated footer"));
            return native(s.left(pos),s.mid(start,end-start));
        }
        if(looksLikeMetadata(s,pos,Marker))return failure(QStringLiteral("missing or invalid native footer"));
        // Earlier JSON-looking headers must not be silently hidden by prose.
        auto first=s.indexOf(Marker);
        if(first!=pos&&looksLikeMetadata(s,first,Marker))return failure(QStringLiteral("ambiguous metadata"));
    }
    for(const auto &marker:{Compact,Old}){
        auto p=s.lastIndexOf(marker);
        if(p>=0&&looksLikeMetadata(s,p,marker)){DecodeResult d;d.kind=Kind::LegacyNeedsConversion;d.diagnostic=QStringLiteral("legacy TXT requires compatibility decoder");return d;}
    }
    if(s.contains(End))return failure(QStringLiteral("orphan metadata footer; explicit plain import required"));
    return plain(s);
}
DecodeResult importLegacy(const QByteArray &bytes){
    QString text;if(!readUnicode(bytes,text))return failure(QStringLiteral("invalid or unsupported legacy encoding / file size"));
    const auto compact=text.lastIndexOf(Compact),old=text.lastIndexOf(Old);
    const auto pos=std::max(compact,old);
    if(pos<0)return failure(QStringLiteral("legacy metadata marker not found"));
    const bool isCompact=compact>old;
    const auto marker=isCompact?Compact:Old;
    const auto body=text.left(pos),json=text.mid(pos+marker.size());
    if(!bodyValid(body))return failure(QStringLiteral("unsupported legacy body or document limit"));
    if(!JsonGuard(json).run())return failure(QStringLiteral("invalid legacy JSON, duplicate keys or metadata limit"));
    QJsonParseError error;
    const auto doc=QJsonDocument::fromJson(json.toUtf8(),&error);
    if(error.error!=QJsonParseError::NoError||!doc.isObject())return failure(QStringLiteral("invalid legacy metadata"));
    const auto meta=doc.object();
    if(!keys(meta,{"c","config","h","p"})||(!isCompact&&meta.contains("c"))||(meta.contains("c")&&meta.contains("config")))
        return failure(QStringLiteral("ambiguous or unsupported legacy metadata"));
    const auto config=meta.contains("c")?meta.value("c"):meta.value("config");
    if(!config.isObject())return failure(QStringLiteral("missing or invalid legacy settings"));
    if(meta.contains("h")!=meta.contains("p")||(meta.contains("h")&&(!meta.value("h").isString()||!meta.value("p").isString())))
        return failure(QStringLiteral("invalid legacy partial style metadata"));
    QStringList warnings;
    auto settings=convertLegacySettings(config.toObject(),warnings);
    if(!settingsValid(settings))return failure(QStringLiteral("legacy settings cannot be represented safely"));
    DecodeResult d;d.kind=Kind::LegacyConverted;d.script.text=body;d.script.settings=settings;
    if(meta.contains("h")){
        if(!isCompact)warnings.append(QStringLiteral("older delimiter does not restore HTML; positional styles not imported"));
        else if(meta.value("p").toString()!=body)warnings.append(QStringLiteral("legacy body changed; positional styles not imported"));
        else warnings.append(QStringLiteral("legacy partial HTML conversion pending; positional styles not imported"));
    }
    d.diagnostic=warnings.join(QStringLiteral("; "));
    return d;
}

EncodeResult encode(const Script &s,bool includeSettings){
    if(!bodyValid(s.text))return {{},QStringLiteral("noncanonical or unsupported text / document limit")};
    if(!includeSettings)return {s.text.toUtf8(),{}};
    if(!s.settings||!settingsValid(*s.settings)||!rangesValid(s,int(s.text.size()),true))return {{},QStringLiteral("invalid settings or style ranges")};
    QJsonArray runs,paras;
    for(const auto &r:s.characterRuns)runs.append(QJsonObject{{"start",r.start},{"length",r.length},{"style",r.style}});
    for(const auto &p:s.paragraphs)paras.append(QJsonObject{{"index",p.index},{"style",p.style}});
    const QJsonObject root{{"format","studio-prompter-script"},{"version",1},{"textUtf16Length",int(s.text.size())},{"textSha256",hash(s.text)},{"settings",*s.settings},{"characterRuns",runs},{"paragraphs",paras}};
    auto json=QJsonDocument(root).toJson(QJsonDocument::Indented);
    if(json.endsWith('\n'))json.chop(1);
    auto out=s.text.toUtf8()+Marker.toUtf8()+json+End.toUtf8()+"\n";
    if(out.size()>MaxFileBytes)return {{},QStringLiteral("encoded file exceeds limit")};
    return {std::move(out),{}};
}
}
