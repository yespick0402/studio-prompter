#include "korean_codec.hpp"
#include "korean_tables.hpp"

namespace prompter::txt {
bool decodeKorean(const QByteArray &in,QString &out,TextEncoding encoding){
    if(in.size()>MaxFileBytes||(encoding!=TextEncoding::CP949&&encoding!=TextEncoding::EUCKR))return false;
    // Explicit selection is not an opportunity to reinterpret a Unicode BOM.
    if(in.startsWith(QByteArray::fromHex("efbbbf"))||in.startsWith(QByteArray::fromHex("fffe"))||
       in.startsWith(QByteArray::fromHex("feff"))||in.startsWith(QByteArray::fromHex("0000feff")))return false;
    const bool cp=encoding==TextEncoding::CP949;
    const unsigned leadMin=cp?0x81:0xa1,trailMin=cp?0x41:0xa1,stride=cp?190:94;
    QString result;result.reserve(in.size());
    for(qsizetype i=0;i<in.size();++i){
        const auto a=static_cast<unsigned char>(in.at(i));
        if(a<0x80){result.append(QChar(static_cast<ushort>(a)));continue;}
        if(a<leadMin||a>0xfe||++i>=in.size())return false;
        const auto b=static_cast<unsigned char>(in.at(i));
        if(b<trailMin||b>0xfe)return false;
        const auto idx=(a-leadMin)*stride+(b-trailMin);
        const auto code=cp?detail::Cp949[idx]:detail::EucKr[idx];
        if(!code)return false;
        result.append(QChar(code));
    }
    out=std::move(result);return true;
}
}
