#pragma once

#include <windows.h>
#include <charconv>
#include <cmath>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace Character3D::GltfJson {

[[noreturn]] inline void Invalid() { throw std::runtime_error("Invalid GLB JSON"); }

struct Value {
    enum Kind { Null, Boolean, Number, String, Array, Object } kind = Null;
    bool boolean = false;
    double number = 0;
    std::wstring string;
    std::vector<Value> array;
    std::map<std::wstring,Value,std::less<>> object;
};

class Parser {
public:
    explicit Parser(std::string_view input) : input_(input) {}
    Value Parse()
    {
        Value value = Read(0);
        Space();
        if (position_ != input_.size()) Invalid();
        return value;
    }
private:
    char Peek() const { return position_ < input_.size() ? input_[position_] : '\0'; }
    char Take() { if (position_ == input_.size()) Invalid(); return input_[position_++]; }
    void Space()
    {
        while (Peek() == ' ' || Peek() == '\t' || Peek() == '\r' || Peek() == '\n') ++position_;
    }
    bool Match(char token)
    {
        Space();
        if (Peek() != token) return false;
        ++position_;
        return true;
    }
    void Expect(char token) { if (!Match(token)) Invalid(); }
    void Literal(std::string_view literal)
    {
        if (input_.substr(position_,literal.size()) != literal) Invalid();
        position_ += literal.size();
    }
    static bool Digit(char c) { return c >= '0' && c <= '9'; }
    void Digits()
    {
        if (!Digit(Peek())) Invalid();
        do { ++position_; } while (Digit(Peek()));
    }
    double ReadNumber()
    {
        const auto first = position_;
        if (Peek() == '-') ++position_;
        if (Peek() == '0') ++position_;
        else Digits();
        if (Peek() == '.') { ++position_; Digits(); }
        if (Peek() == 'e' || Peek() == 'E') {
            ++position_;
            if (Peek() == '+' || Peek() == '-') ++position_;
            Digits();
        }
        double value = 0;
        const auto result = std::from_chars(input_.data()+first,input_.data()+position_,value);
        if (result.ec != std::errc{} || result.ptr != input_.data()+position_ || !std::isfinite(value)) Invalid();
        return value;
    }
    wchar_t Hex()
    {
        unsigned result = 0;
        for (int i=0;i<4;++i) {
            const char c=Take();
            unsigned digit;
            if (Digit(c)) digit=static_cast<unsigned>(c-'0');
            else if (c>='a' && c<='f') digit=static_cast<unsigned>(c-'a'+10);
            else if (c>='A' && c<='F') digit=static_cast<unsigned>(c-'A'+10);
            else Invalid();
            result=result*16+digit;
        }
        return static_cast<wchar_t>(result);
    }
    static void Utf8(std::wstring& out, std::string_view part)
    {
        if (part.empty()) return;
        const int bytes=static_cast<int>(part.size());
        const int size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,part.data(),bytes,nullptr,0);
        if (!size) Invalid();
        const auto start=out.size();
        out.resize(start+size);
        if (MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,part.data(),bytes,out.data()+start,size)!=size)
            Invalid();
    }
    std::wstring ReadString()
    {
        Expect('"');
        std::wstring out;
        for (;;) {
            const auto start=position_;
            while (position_ < input_.size() && Peek() != '"' && Peek() != '\\') {
                if (static_cast<unsigned char>(Peek()) < 32) Invalid();
                ++position_;
            }
            Utf8(out,input_.substr(start,position_-start));
            if (Take()=='"') return out;
            switch (Take()) {
            case '"': out+=L'"'; break;
            case '\\': out+=L'\\'; break;
            case '/': out+=L'/'; break;
            case 'b': out+=L'\b'; break;
            case 'f': out+=L'\f'; break;
            case 'n': out+=L'\n'; break;
            case 'r': out+=L'\r'; break;
            case 't': out+=L'\t'; break;
            case 'u': {
                const wchar_t unit=Hex();
                out+=unit;
                if (unit>=0xd800 && unit<=0xdbff) {
                    if (Take()!='\\' || Take()!='u') Invalid();
                    const wchar_t low=Hex();
                    if (low<0xdc00 || low>0xdfff) Invalid();
                    out+=low;
                } else if (unit>=0xdc00 && unit<=0xdfff) Invalid();
                break;
            }
            default: Invalid();
            }
        }
    }
    Value Read(unsigned depth)
    {
        if (depth>64 || ++nodes_>100000) Invalid();
        Space();
        Value value;
        switch (Peek()) {
        case 'n': Literal("null"); break;
        case 't': Literal("true"); value.kind=Value::Boolean; value.boolean=true; break;
        case 'f': Literal("false"); value.kind=Value::Boolean; break;
        case '"': value.kind=Value::String; value.string=ReadString(); break;
        case '[':
            ++position_;
            value.kind=Value::Array;
            if (!Match(']')) {
                do { value.array.push_back(Read(depth+1)); } while (Match(','));
                Expect(']');
            }
            break;
        case '{':
            ++position_;
            value.kind=Value::Object;
            if (!Match('}')) {
                do {
                    auto key=ReadString();
                    Expect(':');
                    auto member=Read(depth+1);
                    if (!value.object.emplace(std::move(key),std::move(member)).second) Invalid();
                } while (Match(','));
                Expect('}');
            }
            break;
        default: value.kind=Value::Number; value.number=ReadNumber(); break;
        }
        return value;
    }
    std::string_view input_;
    size_t position_=0, nodes_=0;
};

class View {
public:
    explicit View(const Value* value = nullptr) : value_(value) {}
    bool HasKey(std::wstring_view key) const { return Find(key) != nullptr; }
    View GetNamedObject(std::wstring_view key) const { return View(Member(key,Value::Object)); }
    View GetNamedObject(std::wstring_view key, View fallback) const { return HasKey(key) ? GetNamedObject(key) : fallback; }
    View GetNamedArray(std::wstring_view key) const { return View(Member(key,Value::Array)); }
    double GetNamedNumber(std::wstring_view key) const { return Member(key,Value::Number)->number; }
    double GetNamedNumber(std::wstring_view key,double fallback) const { return HasKey(key) ? GetNamedNumber(key) : fallback; }
    bool GetNamedBoolean(std::wstring_view key,bool fallback) const { return HasKey(key) ? Member(key,Value::Boolean)->boolean : fallback; }
    std::wstring_view GetNamedString(std::wstring_view key) const { return Member(key,Value::String)->string; }
    std::wstring_view GetNamedString(std::wstring_view key,std::wstring_view fallback) const
    { return HasKey(key) ? GetNamedString(key) : fallback; }
    unsigned Size() const { return value_ ? static_cast<unsigned>(value_->array.size()) : 0; }
    View GetObjectAt(unsigned i) const { return View(Element(i,Value::Object)); }
    double GetNumberAt(unsigned i) const { return Element(i,Value::Number)->number; }
    std::wstring_view GetStringAt(unsigned i) const { return Element(i,Value::String)->string; }
private:
    const Value* Find(std::wstring_view key) const
    {
        if (!value_) return nullptr;
        const auto it=value_->object.find(key);
        return it==value_->object.end() ? nullptr : &it->second;
    }
    const Value* Member(std::wstring_view key,Value::Kind kind) const
    {
        const auto* field=Find(key);
        if (!field || field->kind!=kind) Invalid();
        return field;
    }
    const Value* Element(unsigned i,Value::Kind kind) const
    {
        if (!value_ || i>=value_->array.size() || value_->array[i].kind!=kind) Invalid();
        return &value_->array[i];
    }
    const Value* value_;
};
}
