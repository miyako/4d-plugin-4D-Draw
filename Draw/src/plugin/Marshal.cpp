// Command parameters and results, converted from the types in the command table.
#include "SdkHost.h"
#include "../core/Text.h"
#include <algorithm>
#include <cmath>

namespace dr::plugin {

namespace {

Value array(PA_PluginParameters p, short i) {
    PA_Variable v = PA_GetVariableParameter(p, i);
    PA_long32 n = std::max<PA_long32>(0, PA_GetArrayNbElements(v));
    Array a;
    switch (PA_GetVariableKind(v)) {
        case eVK_ArrayUnicode: {
            TextArray t;
            for (PA_long32 k = 1; k <= n; ++k) { PA_Unistring u = PA_GetStringInArray(v, k); t.push_back(utf8(u)); }
            return {t};
        }
        case eVK_ArrayReal: for (PA_long32 k = 1; k <= n; ++k) a.push_back(PA_GetRealInArray(v, k)); return {a};
        case eVK_ArrayLongint: for (PA_long32 k = 1; k <= n; ++k) a.push_back(PA_GetLongintInArray(v, k)); return {a};
        case eVK_ArrayInteger: for (PA_long32 k = 1; k <= n; ++k) a.push_back(PA_GetIntegerInArray(v, k)); return {a};
        default: return {};                                                     // error 17 or 5
    }
}
void setArray(PA_PluginParameters p, short i, const Value& value) {
    PA_Variable v = PA_GetVariableParameter(p, i);
    PA_VariableKind kind = PA_GetVariableKind(v);
    if (auto* t = std::get_if<TextArray>(&value.v)) {
        if (kind != eVK_ArrayUnicode) v = PA_CreateVariable(eVK_ArrayUnicode);
        PA_ResizeArray(&v, PA_long32(t->size()));
        for (std::size_t k = 0; k < t->size(); ++k) {
            std::u16string w = toUtf16((*t)[k]);
            PA_Unistring u = PA_CreateUnistring(unichars(w));
            PA_SetStringInArray(v, PA_long32(k + 1), &u);
        }
    } else if (auto* a = std::get_if<Array>(&value.v)) {
        if (kind != eVK_ArrayReal && kind != eVK_ArrayLongint && kind != eVK_ArrayInteger) v = PA_CreateVariable(kind = eVK_ArrayReal);
        PA_ResizeArray(&v, PA_long32(a->size()));
        for (std::size_t k = 0; k < a->size(); ++k) {
            PA_long32 at = PA_long32(k + 1);
            if (kind == eVK_ArrayReal) PA_SetRealInArray(v, at, (*a)[k]);
            else if (kind == eVK_ArrayLongint) PA_SetLongintInArray(v, at, PA_long32(std::clamp(std::trunc((*a)[k]), -2147483648.0, 2147483647.0)));
            else PA_SetIntegerInArray(v, at, short(std::clamp(std::trunc((*a)[k]), -32768.0, 32767.0)));
        }
    } else return;
    PA_SetVariableParameter(p, i, v, 0);
}
Value argument(PA_PluginParameters p, short i, char token) {
    switch (token) {
        case 'L': return {std::int32_t(PA_GetLongParameter(p, i))};
        case '8': return {double(PA_GetDoubleParameter(p, i))};
        case 'T': { PA_Unistring* u = PA_GetStringParameter(p, i); return {u ? utf8(*u) : std::string()}; }
        case 'Y': return array(p, i);
        case 'P': return {PictureValue{pictureBytes(PA_GetPictureParameter(p, i)), ""}};
        case 'J': return {JsonText{objectText(PA_GetObjectParameter(p, i))}};
        default: return {};
    }
}
double number(const Value& v) {
    if (auto* i = std::get_if<std::int32_t>(&v.v)) return *i;
    if (auto* d = std::get_if<double>(&v.v)) return *d;
    return 0;
}
void output(PA_PluginParameters p, short i, char token, const Value& v) {
    switch (token) {
        case 'L': PA_SetLongParameter(p, i, PA_long32(number(v))); break;
        case '8': PA_SetDoubleParameter(p, i, number(v)); break;
        case 'T':
            if (auto* s = std::get_if<std::string>(&v.v)) {
                std::u16string w = toUtf16(*s);
                if (PA_Unistring* u = PA_GetStringParameter(p, i)) PA_SetUnistring(u, unichars(w));
            }
            break;
        case 'Y': setArray(p, i, v); break;
        case 'P': if (auto* q = std::get_if<PictureValue>(&v.v)) PA_SetPictureParameter(p, i, makePicture(q->bytes)); break;
        default: break;
    }
}
void result(PA_PluginParameters p, char token, const Value& v) {
    switch (token) {
        case 'L': PA_ReturnLong(p, PA_long32(number(v))); break;
        case '8': PA_ReturnDouble(p, number(v)); break;
        case 'T': { auto* s = std::get_if<std::string>(&v.v); std::u16string w = s ? toUtf16(*s) : std::u16string(); PA_ReturnString(p, unichars(w)); break; }
        case 'P': { auto* q = std::get_if<PictureValue>(&v.v); PA_ReturnPicture(p, q ? makePicture(q->bytes) : nullptr); break; }
        case 'O': { auto* b = std::get_if<Bytes>(&v.v); PA_ReturnBlob(p, b ? const_cast<std::uint8_t*>(b->data()) : nullptr, b ? PA_long32(b->size()) : 0); break; }
        case 'J': { auto* j = std::get_if<JsonText>(&v.v); PA_ReturnObject(p, j ? parseObject(j->utf8) : nullptr); break; }
        default: break;
    }
}

}  // namespace

void dispatch(std::int32_t selector, PluginBlock* params) {
    auto table = commandTable();
    if (selector < 2 || std::size_t(selector - 2) >= table.size()) return;
    const CommandInfo& c = table[std::size_t(selector - 2)];
    std::vector<Value> args;
    for (std::size_t i = 0; i < c.parameters.size(); ++i)
        args.push_back(c.parameters[i].output ? Value{} : argument(params, short(i + 1), c.parameters[i].token));
    CallResult r = call(host(), selector, args);
    for (const auto& [i, v] : r.outputs) output(params, short(i + 1), c.parameters[std::size_t(i)].token, v);
    if (c.returns) result(params, c.returns, r.result);
}

}  // namespace dr::plugin
