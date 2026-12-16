#include "script_txt.hpp"
#include "output_geometry.hpp"
#include "korean_codec.hpp"
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>
#include <QStringList>
#include <QRegularExpression>
#include <QHash>
#include <QStringView>
#include <utility>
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
bool readUnicode(const QByteArray &in,QString &out,TextEncoding encoding){
    if(in.size()>MaxFileBytes)return false;
    if(encoding!=TextEncoding::Unicode){
        if(!decodeKorean(in,out,encoding))return false;
        if(!validUnicode(out))return false;
        out=normalize(out);return true;
    }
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
bool settingsValidV2(const QJsonObject &o){
    if(o.size()!=6||!o.value("output").isObject()||!output::Geometry::fromJson(o.value("output").toObject()))return false;
    auto classic=o;classic.remove("output");return settingsValid(classic);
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
DecodeResult native(const QString &body,const QString &json,OutputSchema schema){
    if(!bodyValid(body))return failure(QStringLiteral("unsupported text or document limit"));
    if(!JsonGuard(json).run())return failure(QStringLiteral("invalid JSON, duplicate keys or metadata limit"));
    QJsonParseError error;const auto doc=QJsonDocument::fromJson(json.toUtf8(),&error);
    if(error.error!=QJsonParseError::NoError||!doc.isObject())return failure(QStringLiteral("invalid metadata JSON"));
    const auto o=doc.object();
    if(o.size()!=7||!keys(o,{"format","version","textUtf16Length","textSha256","settings","characterRuns","paragraphs"})||
        o.value("format")!=QJsonValue(QStringLiteral("studio-prompter-script"))||
        !number(o.value("version"),1,schema==OutputSchema::Geometry?2:1,true)||!number(o.value("textUtf16Length"),0,MaxTextUnits,true)||
        !hexString(o.value("textSha256"),64,true)||!o.value("settings").isObject()||
        !(o.value("version").toInt()==2?settingsValidV2(o.value("settings").toObject()):settingsValid(o.value("settings").toObject()))||!o.value("characterRuns").isArray()||!o.value("paragraphs").isArray())
        return failure(QStringLiteral("unknown version or invalid schema"));
    const int n=o.value("textUtf16Length").toInt();
    const bool same=n==body.size()&&o.value("textSha256").toString()==hash(body);
    Script s;s.text=body;s.settings=o.value("settings").toObject();
    if(schema==OutputSchema::Geometry&&o.value("version").toInt()==1)s.settings->insert("output",output::Geometry{}.json());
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
QJsonObject convertLegacySettings(const QJsonObject &c,QStringList &warnings,OutputSchema schema){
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
    if(schema==OutputSchema::Classic&&std::abs(width/height-16.0/9.0)>0.001)warnings.append(QStringLiteral("legacy canvas aspect differs; geometry not imported"));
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
        const auto key=QJsonObject{{i.key(),QJsonValue()}};
        if(keys(key,{"canvasWidth","canvasHeight","fontSize","letterSpacing","fontWeight","fontFamily","textColor","bgColor","lineHeight","paraGap","textAlign"}))continue;
        if(schema==OutputSchema::Geometry&&keys(key,{"padLeft","padRight","padTop","padBottom","leadPos","leadEnabled","leadColor","leadOpacity","leadThickness","startOffsetPct","endMode"}))continue;
        ignored.append(i.key());
    }
    if(!ignored.isEmpty())warnings.append(QStringLiteral("legacy settings not imported: ")+ignored.join(QStringLiteral(", ")));
    if(schema==OutputSchema::Classic)warnings.append(QStringLiteral("legacy CSS-to-native geometry is approximate; output geometry not imported"));
    else {
        output::Geometry g;
        const auto warn=[&](const char *key){warnings.append(QStringLiteral("legacy output value not representable: ")+QLatin1String(key)+QStringLiteral("; native default used"));};
        const auto read=[&](const char *key,double fallback,double lo,double hi)->std::optional<double>{
            if(!c.contains(key))return fallback;
            double n=0;if(legacyScalar(c.value(key),n)&&n>=lo&&n<=hi)return n;
            warn(key);return {};
        };
        const auto w=read("canvasWidth",1920,1,8192),h=read("canvasHeight",1080,1,8192);
        if(w&&h&&std::floor(*w)==*w&&std::floor(*h)==*h){
            const auto height=output::Geometry::heightForRatio(int(*w),int(*h));
            if(height)g.canvasHeight=*height;else warn("canvas ratio");
        }else if(w&&h)warn("canvas ratio");
        if(w){
            auto margin=[&](const char *key,int &dest){
                const auto n=read(key,150,0,800);
                if(n){const double bp=*n / *w*10000;
                    if(bp<=4000)dest=int(std::round(bp));else warn(key);}
            };
            margin("padLeft",g.marginLeft);margin("padRight",g.marginRight);
        }else warnings.append(QStringLiteral("legacy horizontal margins not imported without valid canvas width"));
        for(const auto &v:std::initializer_list<std::pair<const char*,double>>{{"padTop",0},{"padBottom",200}}){
            const auto n=read(v.first,v.second,0,1000);
            if(n&&*n!=0)warnings.append(QStringLiteral("legacy ")+QLatin1String(v.first)+QStringLiteral(" padding is not a fixed clipping margin; not imported"));
        }
        if(auto n=read("leadPos",50,0,100))g.leadPosition=int(std::round(*n*100));
        if(!c.contains("leadEnabled"))g.leadVisible=true;
        else if(c.value("leadEnabled").isBool())g.leadVisible=c.value("leadEnabled").toBool();
        else warn("leadEnabled");
        if(!c.contains("leadColor"))g.leadColor=QStringLiteral("#FFFF2222");
        else {const auto col=legacyColor(c.value("leadColor"));if(col.isEmpty())warn("leadColor");else g.leadColor=col;}
        if(auto n=read("leadOpacity",85,0,100))g.leadOpacity=int(std::round(*n));
        if(auto n=read("leadThickness",4,1,60)){
            if(w){const double half=*n*960.0 / *w*2;
                if(half>=1&&half<=50)g.leadThicknessHalfPx=int(std::round(half));else warn("leadThickness");}
            else warn("leadThickness");
        }
        if(auto n=read("startOffsetPct",50,0,120)){
            g.startMode=QStringLiteral("custom");g.startPosition=int(std::round(*n*100));
        }
        if(c.contains("endMode")){
            if(c.value("endMode")=="topScreen")g.endMode=QStringLiteral("top");
            else if(c.value("endMode")!="leadLine")warn("endMode");
        }
        // Existing legacy font/range scaling stays unchanged. The new
        // portable geometry is approximate and never applies device state.
        warnings.append(QStringLiteral("legacy CSS-to-native geometry is approximate; reference ratio, margins and line settings converted where representable"));
        o.insert("output",g.json());
    }
    return o;
}

// Inert subset of browser-serialized editor HTML. No DOM, Qt rich-text
// parser, JS, CSS engine, resource loader, or file/network operation.
struct LegacyFrame {QString tag;QJsonObject chars;double row=1.5;QString align;};
bool htmlEntities(const QString &in,QString &out){
    out.clear();
    for(qsizetype i=0;i<in.size();++i){
        if(in.at(i)!=u'&'){out+=in.at(i);continue;}
        const auto end=in.indexOf(u';',i+1);
        if(end<0||end-i>16)return false;
        const auto name=in.mid(i+1,end-i-1);uint cp=0;
        if(name=="amp")cp='&';else if(name=="lt")cp='<';else if(name=="gt")cp='>';
        else if(name=="quot")cp='"';else if(name=="apos")cp='\'';else if(name=="nbsp")cp=0xa0;
        else if(name.startsWith(u'#')){
            bool ok=false;const bool hex=name.size()>1&&(name.at(1)==u'x'||name.at(1)==u'X');
            cp=name.mid(hex?2:1).toUInt(&ok,hex?16:10);
            if(!ok||cp==0||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return false;
        }else return false;
        if(cp<=0xffff)out+=QChar(static_cast<ushort>(cp));
        else{cp-=0x10000;out+=QChar(static_cast<ushort>(0xd800+(cp>>10)));out+=QChar(static_cast<ushort>(0xdc00+(cp&1023)));}
        i=end;
    }
    return validUnicode(out);
}
bool cssNumber(QString s,double &v,bool px=false){
    s=s.trimmed();
    if(px){if(!s.endsWith(QStringLiteral("px"),Qt::CaseInsensitive))return false;s.chop(2);}
    return legacyScalar(QJsonValue(s),v);
}
bool htmlColor(QString s,QJsonValue &out,bool highlight){
    s=s.trimmed().toLower();
    if(highlight&&s=="transparent"){out=QJsonValue(QJsonValue::Null);return true;}
    const auto hex=legacyColor(QJsonValue(s));if(!hex.isEmpty()){out=hex;return true;}
    // Browser style serialization commonly uses rgb()/rgba().
    static const QRegularExpression rgb(QStringLiteral(R"(^rgb\(\s*(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})\s*\)$)"));
    static const QRegularExpression rgba(QStringLiteral(R"(^rgba\(\s*(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(0(?:\.\d+)?|1(?:\.0+)?)\s*\)$)"));
    auto m=rgb.match(s);bool alpha=false;if(!m.hasMatch()){m=rgba.match(s);alpha=true;}
    if(m.hasMatch()){
        int r=m.captured(1).toInt(),g=m.captured(2).toInt(),b=m.captured(3).toInt();
        if(r>255||g>255||b>255)return false;
        int a=alpha?int(std::round(m.captured(4).toDouble()*255)):255;
        out=QStringLiteral("#%1%2%3%4").arg(a,2,16,QChar(u'0')).arg(r,2,16,QChar(u'0')).arg(g,2,16,QChar(u'0')).arg(b,2,16,QChar(u'0')).toUpper();return true;
    }
    // A small named set; unknown CSS values fail closed.
    static const QHash<QString,QString> named{{"black","#FF000000"},{"white","#FFFFFFFF"},{"red","#FFFF0000"},{"green","#FF008000"},{"blue","#FF0000FF"},{"yellow","#FFFFFF00"},{"lime","#FF00FF00"}};
    auto it=named.constFind(s);if(it==named.cend())return false;out=it.value();return true;
}
class LegacyHtml {
    const QString &html;const QString &body;double scale;
    const QJsonObject &settings;
    QVector<LegacyFrame> stack;
    QVector<CharacterRun> runs;
    QVector<Paragraph> paras;
    QString rebuilt;
    QStringList notices;
    qsizetype pos=0;int paragraph=0,tagCount=0;
    bool seen=false,mixedRow=false,mixedAlign=false;
    double paraRow=1.5;QString paraAlign;
    void warn(const QString &s){if(!notices.contains(s)&&notices.size()<32)notices.append(s);}
    void observe(const LegacyFrame &f){
        if(!seen){seen=true;paraRow=f.row;paraAlign=f.align;}
        else{mixedRow|=std::abs(paraRow-f.row)>1e-9;mixedAlign|=paraAlign!=f.align;}
    }
    void finishPara(const LegacyFrame &f){
        if(!seen)observe(f);
        QJsonObject p;
        if(mixedRow)warn(QStringLiteral("mixed inline line-height not imported for affected paragraph"));
        else if(std::abs(paraRow-settings.value("rowFactor").toDouble())>1e-9)p.insert("rowFactor",paraRow);
        if(mixedAlign)warn(QStringLiteral("mixed inline alignment not imported for affected paragraph"));
        else if(paraAlign!=settings.value("alignment").toString())p.insert("alignment",paraAlign);
        if(!p.isEmpty())paras.append(Paragraph{paragraph,p});
        ++paragraph;seen=false;mixedRow=false;mixedAlign=false;
    }
    bool append(QString text,const LegacyFrame &f){
        text.replace(QStringLiteral("\r\n"),QStringLiteral("\n"));text.replace(u'\r',u'\n');
        // The old writer removes U+200B from DOM text; body is authoritative.
        text.remove(QChar(0x200b));
        if(rebuilt.size()+text.size()>body.size()||QStringView(body).mid(rebuilt.size(),text.size())!=QStringView(text))return false;
        qsizetype start=0;
        while(start<text.size()){
            auto end=text.indexOf(u'\n',start);if(end<0)end=text.size();
            const int len=int(end-start);
            if(len){
                observe(f);
                const int at=int(rebuilt.size());
                if(!f.chars.isEmpty()){
                    if(!runs.isEmpty()&&runs.back().start+runs.back().length==at&&runs.back().style==f.chars)runs.back().length+=len;
                    else runs.append(CharacterRun{at,len,f.chars});
                }
                rebuilt+=text.mid(start,len);
            }
            if(end<text.size()){finishPara(f);rebuilt+=u'\n';}
            start=end+1;
        }
        return true;
    }
    bool prop(LegacyFrame &f,const QString &key,QString value){
        value=value.trimmed();if(value.isEmpty())return true;
        if(value.size()>4096)return false;
        double n=0;
        if(key=="font-size"||key=="letter-spacing"){
            if(key=="letter-spacing"&&value=="normal")n=0;
            else if(!cssNumber(value,n,true))return false;
            n*=scale;
            if(key=="font-size"){
                const auto rounded=std::round(n);
                if(rounded<12||rounded>160)return false;
                if(std::abs(rounded-n)>1e-9)warn(QStringLiteral("partial font size rounded to integer pixels"));
                f.chars.insert("fontSize",rounded);f.chars.insert("sizeUnit","px");
            }else{
                if(n< -10||n>40)return false;
                f.chars.insert("spacing",n);f.chars.insert("spacingType","absolute");
            }
        }else if(key=="font-family"){
            QJsonArray a;if(!legacyFamilies(QJsonValue(value),a))return false;f.chars.insert("fontFamilies",a);
        }else if(key=="font-weight"){
            if(value=="bold")n=700;else if(value=="normal")n=400;
            else if(!cssNumber(value,n))return false;
            if(n<100||n>900||std::floor(n)!=n)return false;f.chars.insert("weight",n);
        }else if(key=="color"||key=="background-color"){
            QJsonValue c;if(!htmlColor(value,c,key=="background-color"))return false;f.chars.insert(key=="color"?"foreground":"highlight",c);
        }else if(key=="font-style"){
            if(value!="italic"&&value!="normal")return false;f.chars.insert("italic",value=="italic");
        }else if(key=="text-decoration"||key=="text-decoration-line"){
            auto parts=value.simplified().split(u' ');
            for(const auto &p:parts)if(p!="underline"&&p!="line-through"&&p!="none")return false;
            if(parts.contains("none")&&parts.size()!=1)return false;
            f.chars.insert("underline",parts.contains("underline"));f.chars.insert("strike",parts.contains("line-through"));
        }else if(key=="line-height"){
            if(!cssNumber(value,n)||n<.5||n>5)return false;f.row=n;
        }else if(key=="text-align"){
            if(!legacyAlign(QJsonValue(value)))return false;f.align=value;
        }else if(key=="display"){
            if(value!="block"&&value!="inline"&&value!="inline-block")return false;
            if(value!="inline")warn(QStringLiteral("legacy display geometry not reproduced"));
        }else if(key=="vertical-align"){
            if(value!="baseline")return false;
        }else return false;
        return true;
    }
    bool css(LegacyFrame &f,const QString &value){
        if(value.size()>16384||value.contains(u'\\')||value.contains(QStringLiteral("/*"))||value.contains(u'!'))return false;
        for(const auto &decl:value.split(u';')){
            if(decl.trimmed().isEmpty())continue;
            auto colon=decl.indexOf(u':');if(colon<=0)return false;
            if(!prop(f,decl.left(colon).trimmed().toLower(),decl.mid(colon+1)))return false;
        }
        return true;
    }
    bool attrs(LegacyFrame &f,const QHash<QString,QString> &a){
        for(auto i=a.cbegin();i!=a.cend();++i){
            const auto k=i.key();
            if(k!="class"&&k!="style"&&k!="data-p-fontsize"&&k!="data-p-letterspacing"&&k!="data-p-lineheight"&&k!="data-p-align"&&k!="data-no-para-gap"&&k!="align"&&k!="color"&&k!="face")return false;
            if(k=="class"){
                for(const auto &cl:i.value().simplified().split(u' ',Qt::SkipEmptyParts))if(cl!="partial-token")return false;
            }
        }
        if(a.contains("color")&&!prop(f,"color",a.value("color")))return false;
        if(a.contains("face")&&!prop(f,"font-family",a.value("face")))return false;
        if(a.contains("align")&&!prop(f,"text-align",a.value("align")))return false;
        if(a.contains("style")&&!css(f,a.value("style")))return false;
        // Legacy preparePrompterHTML applies data attributes over inline CSS.
        for(const auto &kv:{std::pair<const char *,const char *>{"data-p-fontsize","font-size"},{"data-p-letterspacing","letter-spacing"},{"data-p-lineheight","line-height"},{"data-p-align","text-align"}})
            if(a.contains(kv.first)&&!prop(f,QString::fromLatin1(kv.second),a.value(kv.first)))return false;
        if(a.contains("data-no-para-gap")){
            if(a.value("data-no-para-gap")!="true")return false;
            warn(QStringLiteral("legacy data-no-para-gap exclusion not imported"));
        }
        return style(f.chars);
    }
    bool name(QString &out){
        const auto start=pos;
        while(pos<html.size()){
            const auto c=html.at(pos).unicode();
            if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'))break;
            ++pos;
        }
        if(pos==start||pos-start>64)return false;
        out=html.mid(start,pos-start).toLower();return true;
    }
    void ws(){while(pos<html.size()&&html.at(pos).isSpace())++pos;}
    bool take(QChar c){if(pos<html.size()&&html.at(pos)==c){++pos;return true;}return false;}
    bool tag(){
        if(++tagCount>2000000||!take(u'<'))return false;
        const bool closing=take(u'/');QString n;if(!name(n))return false;
        if(closing){ws();if(!take(u'>')||stack.size()==1||stack.back().tag!=n)return false;stack.pop_back();return true;}
        if(n!="span"&&n!="div"&&n!="p"&&n!="br"&&n!="b"&&n!="strong"&&n!="i"&&n!="em"&&n!="u"&&n!="s"&&n!="strike"&&n!="font")return false;
        QHash<QString,QString> a;bool self=false;
        while(true){
            ws();if(take(u'>'))break;
            if(take(u'/')){if(!take(u'>'))return false;self=true;break;}
            QString k;if(!name(k)||a.contains(k)||a.size()>=16)return false;
            ws();if(!take(u'='))return false;ws();
            if(pos>=html.size())return false;const auto quote=html.at(pos++);
            if(quote!=u'"'&&quote!=u'\'')return false;
            const auto end=html.indexOf(quote,pos);
            if(end<0||end-pos>16384)return false;
            QString v;if(!htmlEntities(html.mid(pos,end-pos),v))return false;pos=end+1;a.insert(k,v);
        }
        if(self&&n!="br")return false;
        auto f=stack.back();f.tag=n;
        if(n=="b"||n=="strong")f.chars.insert("weight",700);
        if(n=="i"||n=="em")f.chars.insert("italic",true);
        if(n=="u")f.chars.insert("underline",true);
        if(n=="s"||n=="strike")f.chars.insert("strike",true);
        if(!attrs(f,a))return false;
        if(n=="br")return append(QStringLiteral("\n"),f);
        // Match extractCleanPlainTextFromDOM's *opening* DIV/P boundary.
        if((n=="div"||n=="p")&&!rebuilt.isEmpty()&&!rebuilt.endsWith(u'\n'))
            if(!append(QStringLiteral("\n"),stack.back()))return false;
        if(stack.size()>=64)return false;stack.append(f);return true;
    }
public:
    LegacyHtml(const QString &h,const QString &b,double sc,const QJsonObject &s):html(h),body(b),scale(sc),settings(s){
        LegacyFrame root;root.row=s.value("rowFactor").toDouble();root.align=s.value("alignment").toString();stack.append(root);
    }
    bool run(Script &out,QStringList &warnings,OutputSchema schema){
        if(html.size()>16ll*1024*1024||!validUnicode(html))return false;
        rebuilt.reserve(body.size());
        while(pos<html.size()){
            if(html.at(pos)==u'<'){if(!tag())return false;}
            else{
                auto end=html.indexOf(u'<',pos);if(end<0)end=html.size();
                QString decoded;if(!htmlEntities(html.mid(pos,end-pos),decoded)||!append(decoded,stack.back()))return false;pos=end;
            }
        }
        if(stack.size()!=1||rebuilt!=body)return false;
        finishPara(stack.back());
        Script candidate=out;candidate.characterRuns=std::move(runs);candidate.paragraphs=std::move(paras);
        if(!rangesValid(candidate,int(body.size()),true)||!encode(candidate,true,schema).ok())return false;
        out=std::move(candidate);warnings.append(notices);return true;
    }
};

}
bool readStrictJsonObject(const QByteArray &bytes,QJsonObject &out,QString &why){
    QString json;
    if(!readUnicode(bytes,json,TextEncoding::Unicode)||!JsonGuard(json).run()){
        why=QStringLiteral("invalid Unicode JSON, duplicate keys or metadata limit");return false;
    }
    QJsonParseError error;const auto doc=QJsonDocument::fromJson(json.toUtf8(),&error);
    if(error.error!=QJsonParseError::NoError||!doc.isObject()){
        why=QStringLiteral("invalid JSON object");return false;
    }
    out=doc.object();why.clear();return true;
}
bool convertLegacyPresetSettings(const QJsonObject &config,QJsonObject &out,QStringList &warnings){
    QStringList notices;
    auto value=convertLegacySettings(config,notices,OutputSchema::Geometry);
    if(!settingsValidV2(value))return false;
    out=std::move(value);warnings.append(notices);return true;
}
QString header(){return Marker;}
QString footer(){return End;}
QJsonObject defaultSettings(OutputSchema schema){
    QJsonObject f{{"fontFamilies",QJsonArray{QStringLiteral("sans-serif")}},{"fontSize",45},{"sizeUnit","px"},{"weight",400},{"spacing",0},{"spacingType","absolute"},{"italic",false},{"underline",false},{"strike",false},{"foreground","#FFFFFFFF"},{"highlight",QJsonValue(QJsonValue::Null)}};
    QJsonObject o{{"defaultStyle",f},{"rowFactor",1.5},{"blankFactor",.3},{"alignment","center"},{"background","#FF000000"}};
    if(schema==OutputSchema::Geometry)o.insert("output",output::Geometry{}.json());return o;
}
DecodeResult decode(const QByteArray &bytes,bool forcePlain,TextEncoding encoding,OutputSchema schema){
    QString s;if(!readUnicode(bytes,s,encoding))return failure(QStringLiteral("invalid or unsupported encoding / file size"));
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
            return native(s.left(pos),s.mid(start,end-start),schema);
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
DecodeResult importLegacy(const QByteArray &bytes,TextEncoding encoding,OutputSchema schema){
    QString text;if(!readUnicode(bytes,text,encoding))return failure(QStringLiteral("invalid or unsupported legacy encoding / file size"));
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
    auto settings=convertLegacySettings(config.toObject(),warnings,schema);
    if(!(schema==OutputSchema::Geometry?settingsValidV2(settings):settingsValid(settings)))return failure(QStringLiteral("legacy settings cannot be represented safely"));
    DecodeResult d;d.kind=Kind::LegacyConverted;d.script.text=body;d.script.settings=settings;
    if(meta.contains("h")){
        if(!isCompact)warnings.append(QStringLiteral("older delimiter does not restore HTML; positional styles not imported"));
        else if(normalize(meta.value("p").toString())!=body)warnings.append(QStringLiteral("legacy body changed; positional styles not imported"));
        else {
            double width=1920,raw=0;
            if(legacyScalar(config.toObject().value("canvasWidth"),raw)&&raw>=1&&raw<=16384)width=raw;
            const auto html=meta.value("h").toString();
            LegacyHtml reader(html,body,960.0/width,settings);
            if(!reader.run(d.script,warnings,schema))warnings.append(QStringLiteral("legacy HTML unsupported, unsafe or text mismatch; positional styles not imported"));
        }
    }
    d.diagnostic=warnings.join(QStringLiteral("; "));
    return d;
}

EncodeResult encode(const Script &s,bool includeSettings,OutputSchema schema){
    if(!bodyValid(s.text))return {{},QStringLiteral("noncanonical or unsupported text / document limit")};
    if(!includeSettings)return {s.text.toUtf8(),{}};
    if(!s.settings||!(schema==OutputSchema::Geometry?settingsValidV2(*s.settings):settingsValid(*s.settings))||!rangesValid(s,int(s.text.size()),true))return {{},QStringLiteral("invalid settings or style ranges")};
    QJsonArray runs,paras;
    for(const auto &r:s.characterRuns)runs.append(QJsonObject{{"start",r.start},{"length",r.length},{"style",r.style}});
    for(const auto &p:s.paragraphs)paras.append(QJsonObject{{"index",p.index},{"style",p.style}});
    const QJsonObject root{{"format","studio-prompter-script"},{"version",schema==OutputSchema::Geometry?2:1},{"textUtf16Length",int(s.text.size())},{"textSha256",hash(s.text)},{"settings",*s.settings},{"characterRuns",runs},{"paragraphs",paras}};
    auto json=QJsonDocument(root).toJson(QJsonDocument::Indented);
    if(json.endsWith('\n'))json.chop(1);
    auto out=s.text.toUtf8()+Marker.toUtf8()+json+End.toUtf8()+"\n";
    if(out.size()>MaxFileBytes)return {{},QStringLiteral("encoded file exceeds limit")};
    return {std::move(out),{}};
}

namespace {
const QString EditableMarker=QStringLiteral("\n\n--- [STUDIO_PROMPTER_EDITABLE_V3] ---\n");
const QString EditableEnd=QStringLiteral("\n--- [STUDIO_PROMPTER_EDITABLE_END] ---");
struct Field { const char *key; const char *label; char type; };
using Fields=QVector<Field>;
const Fields &styleFields(){
    static const Fields f{{"fontFamilies","글꼴",'f'},{"fontSize","글자 크기",'n'},{"sizeUnit","글자 크기 단위",'s'},
        {"weight","글자 굵기 (100~900)",'n'},{"spacing","자간",'n'},{"spacingType","자간 방식",'t'},
        {"italic","기울임",'b'},{"underline","밑줄",'b'},{"strike","취소선",'b'},
        {"foreground","글자 색상",'c'},{"highlight","글자 음영",'c'}};
    return f;
}
const Fields &infoFields(){static const Fields f{{"version","형식 버전",'n'},{"textUtf16Length","본문 길이 (UTF-16)",'n'},{"textSha256","본문 확인값 (자동)",'s'}};return f;}
const Fields &globalFields(){static const Fields f{{"rowFactor","행간 (배)",'n'},{"blankFactor","빈 줄 간격 (배)",'n'},{"alignment","정렬",'a'},{"background","배경 색상",'c'}};return f;}
const Fields &geometryFields(){static const Fields f{
    {"canvasHeight","기준 화면 높이 (너비 960)",'n'},
    {"marginLeft","왼쪽 여백 (%)",'p'},{"marginRight","오른쪽 여백 (%)",'p'},
    {"marginTop","위쪽 여백 (%)",'p'},{"marginBottom","아래쪽 여백 (%)",'p'},
    {"leadPosition","리드선 위치 (%)",'p'},{"leadVisible","리드선 표시",'b'},{"leadColor","리드선 색상",'c'},
    {"leadOpacity","리드선 불투명도 (%)",'n'},{"leadThicknessHalfPx","리드선 두께 (px)",'h'},
    {"startMode","시작 방식",'m'},{"startPosition","시작 위치 (%)",'p'},{"endMode","종료 방식",'m'}};return f;}
const Fields &runFields(){static const Fields f=[](){Fields x{{"start","시작 위치 (UTF-16, 0부터)",'n'},{"length","길이 (UTF-16)",'n'}};x+=styleFields();return x;}();return f;}
const Fields &paraFields(){static const Fields f{{"index","문단 번호 (0부터)",'n'},{"rowFactor","행간 (배)",'n'},{"alignment","정렬",'a'}};return f;}
QString scalarJson(const QJsonValue &v){
    auto b=QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(b.mid(1,b.size()-2));
}
QString fieldText(const QJsonValue &v,char type){
    if(type=='n')return scalarJson(v);
    if(type=='p')return QString::number(v.toInt()/100.0,'f',2);
    if(type=='h')return QString::number(v.toInt()/2.0,'f',1);
    if(type=='b')return v.toBool()?QStringLiteral("사용"):QStringLiteral("사용 안 함");
    if(type=='c'&&v.isNull())return QStringLiteral("없음");
    if(type=='a')return v=="left"?QStringLiteral("왼쪽"):v=="center"?QStringLiteral("가운데"):QStringLiteral("오른쪽");
    if(type=='t')return v=="absolute"?QStringLiteral("고정"):QStringLiteral("비율");
    if(type=='m')return v=="lead"?QStringLiteral("리드선"):v=="custom"?QStringLiteral("직접 지정"):QStringLiteral("화면 위쪽");
    if(type=='f'){
        const auto a=v.toArray();
        if(a.size()==1){
            const auto name=a.at(0).toString();
            bool safe=name==name.trimmed()&&!name.startsWith(u'[');
            for(auto ch:name)if(ch.unicode()<32||ch.unicode()==0x7f||ch.unicode()==0x2028||ch.unicode()==0x2029)safe=false;
            if(safe)return name;
        }
        return QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact));
    }
    return v.toString();
}
bool fieldValue(const QString &s,char type,QJsonValue &v){
    if(s.isEmpty())return false;
    if(type=='n'){
        QJsonParseError e;const auto d=QJsonDocument::fromJson((QStringLiteral("[")+s+QStringLiteral("]")).toUtf8(),&e);
        if(e.error!=QJsonParseError::NoError||!d.isArray()||d.array().size()!=1||!d.array().at(0).isDouble())return false;
        v=d.array().at(0);return true;
    }
    if(type=='p'||type=='h'){
        // Parse decimal fractions exactly; no rounding or silent clamping.
        static const QRegularExpression re(QStringLiteral(R"(^([0-9]{1,5})(?:\.([0-9]{1,2}))?$)"));
        const auto m=re.match(s);if(!m.hasMatch())return false;
        const int fraction=m.captured(2).leftJustified(2,u'0').toInt();
        const int hundred=m.captured(1).toInt()*100+fraction;
        if(type=='h'&&hundred%50!=0)return false;
        v=type=='p'?hundred:hundred/50;return true;
    }
    if(type=='b'){
        if(s==QStringLiteral("사용"))v=true;else if(s==QStringLiteral("사용 안 함"))v=false;else return false;return true;
    }
    if(type=='c'){
        if(s==QStringLiteral("없음"))v=QJsonValue(QJsonValue::Null);
        else if(s.size()==7&&s.startsWith(u'#'))v=QStringLiteral("#FF")+s.mid(1);
        else v=s;
        return true;
    }
    if(type=='a'){
        if(s==QStringLiteral("왼쪽"))v=QStringLiteral("left");else if(s==QStringLiteral("가운데"))v=QStringLiteral("center");else if(s==QStringLiteral("오른쪽"))v=QStringLiteral("right");else return false;return true;
    }
    if(type=='t'){
        if(s==QStringLiteral("고정"))v=QStringLiteral("absolute");else if(s==QStringLiteral("비율"))v=QStringLiteral("percentage");else return false;return true;
    }
    if(type=='m'){
        if(s==QStringLiteral("리드선"))v=QStringLiteral("lead");else if(s==QStringLiteral("직접 지정"))v=QStringLiteral("custom");else if(s==QStringLiteral("화면 위쪽"))v=QStringLiteral("top");else return false;return true;
    }
    if(type=='f'){
        if(!s.startsWith(u'[')){v=QJsonArray{s};return true;}
        QJsonObject o;QString why;
        if(!readStrictJsonObject((QStringLiteral("{\"fonts\":")+s+QStringLiteral("}")).toUtf8(),o,why)||!o.value("fonts").isArray()||o.size()!=1)return false;
        v=o.value("fonts");return true;
    }
    v=s;return true;
}
QString sectionName(const char *label,int index=0){
    return QStringLiteral("[")+QString::fromUtf8(label)+(index?QStringLiteral(" ")+QString::number(index):QString())+QStringLiteral("]");
}
void writeSection(QString &out,const QString &name,const QJsonObject &obj,const Fields &fields){
    out+=name+u'\n';
    for(const auto &f:fields)if(obj.contains(QLatin1String(f.key)))
        out+=QString::fromUtf8(f.label)+QStringLiteral(" = ")+fieldText(obj.value(QLatin1String(f.key)),f.type)+u'\n';
}
class EditableReader {
    const QString &s; qsizetype p=0;
public:
    explicit EditableReader(const QString &text):s(text){}
    bool done()const{return p==s.size();}
    QString peek()const{
        if(done())return {};
        auto end=s.indexOf(u'\n',p);if(end<0)end=s.size();
        if(end-p>32768)return {};
        return s.mid(p,end-p).trimmed();
    }
    void advance(){auto end=s.indexOf(u'\n',p);p=end<0?s.size():end+1;}
    bool section(const QString &name,const Fields &fields,QJsonObject &out){
        if(peek()!=name)return false;
        advance();out={};
        while(!done()){
            const auto line=peek();if(line.isEmpty())return false;
            if(line.startsWith(u'['))break;
            const auto equal=line.indexOf(u'=');if(equal<=0)return false;
            const auto key=line.left(equal).trimmed(),val=line.mid(equal+1).trimmed();
            const Field *field=nullptr;
            for(const auto &f:fields)if(key==QString::fromUtf8(f.label)){field=&f;break;}
            if(!field||out.contains(QLatin1String(field->key)))return false;
            QJsonValue value;if(!fieldValue(val,field->type,value))return false;
            out.insert(QLatin1String(field->key),value);advance();
        }
        return true;
    }
};
}
EncodeResult encodeEditable(const Script &s){
    // Use the same complete portable schema and range validation as the
    // canonical internal encoder. Recovery, preset and dirty-state bytes do not change.
    if(!bodyValid(s.text)||!s.settings||!settingsValidV2(*s.settings)||!rangesValid(s,int(s.text.size()),true))
        return {{},QStringLiteral("invalid editable settings or style ranges")};
    QString meta;
    writeSection(meta,sectionName("문서 정보"),QJsonObject{{"version",3},{"textUtf16Length",int(s.text.size())},{"textSha256",hash(s.text)}},infoFields());
    writeSection(meta,sectionName("기본 서식"),s.settings->value("defaultStyle").toObject(),styleFields());
    writeSection(meta,sectionName("문단 기본값"),*s.settings,globalFields());
    writeSection(meta,sectionName("송출 설정"),s.settings->value("output").toObject(),geometryFields());
    int index=0;
    for(const auto &r:s.characterRuns){
        auto o=r.style;o.insert("start",r.start);o.insert("length",r.length);
        writeSection(meta,sectionName("부분 서식",++index),o,runFields());
        if(meta.size()>MaxFileBytes)return {{},QStringLiteral("editable file exceeds limit")};
    }
    index=0;
    for(const auto &p:s.paragraphs){
        auto o=p.style;o.insert("index",p.index);++index;
        writeSection(meta,sectionName("문단 서식",index),o,paraFields());
        if(o.contains("initialStyle"))writeSection(meta,sectionName("문단 시작 서식",index),o.value("initialStyle").toObject(),styleFields());
        if(meta.size()>MaxFileBytes)return {{},QStringLiteral("editable file exceeds limit")};
    }
    meta.chop(1);
    auto bytes=s.text.toUtf8()+EditableMarker.toUtf8()+meta.toUtf8()+EditableEnd.toUtf8()+"\n";
    if(bytes.size()>MaxFileBytes)return {{},QStringLiteral("editable file exceeds limit")};
    return {std::move(bytes),{}};
}
DecodeResult decodeEditable(const QByteArray &bytes){
    QString s;if(!readUnicode(bytes,s,TextEncoding::Unicode))return failure(QStringLiteral("invalid editable Unicode or file size"));
    const auto pos=s.lastIndexOf(EditableMarker);
    auto end=s.size();if(s.endsWith(u'\n'))--end;
    if(pos<0||end<EditableEnd.size()||s.mid(end-EditableEnd.size(),EditableEnd.size())!=EditableEnd)
        return failure(QStringLiteral("missing editable metadata boundary"));
    const auto start=pos+EditableMarker.size();end-=EditableEnd.size();
    if(end<start||!bodyValid(s.left(pos)))return failure(QStringLiteral("invalid editable body or boundary"));
    const auto meta=s.mid(start,end-start);
    EditableReader reader(meta);QJsonObject info,style,global,geometry;
    if(!reader.section(sectionName("문서 정보"),infoFields(),info)||
       !reader.section(sectionName("기본 서식"),styleFields(),style)||
       !reader.section(sectionName("문단 기본값"),globalFields(),global)||
       !reader.section(sectionName("송출 설정"),geometryFields(),geometry)||
       info.size()!=3||!number(info.value("version"),3,3,true)||!number(info.value("textUtf16Length"),0,MaxTextUnits,true))
        return failure(QStringLiteral("invalid editable sections or version"));
    const int n=info.value("textUtf16Length").toInt();
    global.insert("defaultStyle",style);global.insert("output",geometry);
    QJsonArray runs,paras;
    for(int i=1;!reader.done()&&reader.peek()==sectionName("부분 서식",i);++i){
        QJsonObject o;if(i>n||!reader.section(sectionName("부분 서식",i),runFields(),o))return failure(QStringLiteral("invalid editable run"));
        const auto startValue=o.take("start"),length=o.take("length");
        runs.append(QJsonObject{{"start",startValue},{"length",length},{"style",o}});
    }
    for(int i=1;!reader.done()&&reader.peek()==sectionName("문단 서식",i);++i){
        QJsonObject o;if(i>n+1||!reader.section(sectionName("문단 서식",i),paraFields(),o))return failure(QStringLiteral("invalid editable paragraph"));
        const auto index=o.take("index");
        if(!reader.done()&&reader.peek()==sectionName("문단 시작 서식",i)){
            QJsonObject initial;if(!reader.section(sectionName("문단 시작 서식",i),styleFields(),initial))return failure(QStringLiteral("invalid editable initial style"));
            o.insert("initialStyle",initial);
        }
        paras.append(QJsonObject{{"index",index},{"style",o}});
    }
    if(!reader.done())return failure(QStringLiteral("unexpected or duplicate editable section"));
    const QJsonObject root{{"format","studio-prompter-script"},{"version",2},{"textUtf16Length",info.value("textUtf16Length")},
        {"textSha256",info.value("textSha256")},{"settings",global},{"characterRuns",runs},{"paragraphs",paras}};
    // Reuse the exact legacy native validator, including stored body digest,
    // Unicode boundaries and the EditedBody review path. No executable interpretation.
    return native(s.left(pos),QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact)),OutputSchema::Geometry);
}


DecodeResult decodeExternal(const QByteArray &bytes,bool forcePlain,TextEncoding encoding,OutputSchema schema){
    if(forcePlain)return decode(bytes,true,encoding,schema);
    QString s;
    if(!readUnicode(bytes,s,encoding))return failure(QStringLiteral("invalid or unsupported encoding / file size"));
    const auto newestOld=std::max({s.lastIndexOf(Marker),s.lastIndexOf(Compact),s.lastIndexOf(Old)});
    const auto editable=s.lastIndexOf(EditableMarker);
    const auto editableEnd=s.lastIndexOf(EditableEnd);
    // Only the last actual envelope can be metadata. Old complete native
    // files may contain editable delimiters in their script body, and vice versa.
    // A malformed newest editable suffix must fail closed, not become plain text.
    if((editable>=0&&editable>newestOld)||(editableEnd>=0&&editableEnd>newestOld&&editable<0)){
        if(schema!=OutputSchema::Geometry)return failure(QStringLiteral("editable TXT requires geometry schema"));
        return decodeEditable(encoding==TextEncoding::Unicode?bytes:s.toUtf8());
    }
    return decode(bytes,false,encoding,schema);
}

}
