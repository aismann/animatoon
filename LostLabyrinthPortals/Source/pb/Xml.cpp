#include "pb/Xml.h"

#include "pb/Platform.h"

#include "pugixml/pugixml.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <format>
#include <string_view>

namespace pb
{

namespace
{

// pugixml returns const char* (upstream) or string_view (Axmol's fork); std::string takes both
template <class S>
std::string toString(const S& s)
{
    return std::string(s);
}

// copy one pugixml element into our DOM. Text is all direct character data (PCDATA and CDATA)
// concatenated, exactly like the old hand-written parser did.
void copyElement(const pugi::xml_node& src, XmlNode& dst)
{
    dst.name = toString(src.name());
    for (auto a : src.attributes())
        dst.attrs.emplace_back(toString(a.name()), toString(a.value()));
    for (auto c : src.children())
    {
        switch (c.type())
        {
        case pugi::node_pcdata:
        case pugi::node_cdata: dst.text += toString(c.value()); break;
        case pugi::node_element: copyElement(c, *dst.add(toString(c.name()))); break;
        default: break;  // comments, processing instructions
        }
    }
}

std::string escape(const std::string& in, bool attr)
{
    std::string out;
    for (char c : in)
    {
        switch (c)
        {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"':
            if (attr)
                out += "&quot;";
            else
                out += c;
            break;
        default: out += c;
        }
    }
    return out;
}

void writeNode(std::string& out, const XmlNode& n, int depth)
{
    std::string ind((size_t)depth * 2, ' ');
    out += ind + "<" + n.name;
    for (auto& a : n.attrs)
        out += " " + a.first + "=\"" + escape(a.second, true) + "\"";
    bool hasText = !trim(n.text).empty();
    if (n.children.empty() && !hasText)
    {
        out += "/>\n";
        return;
    }
    out += ">";
    if (hasText)
        out += escape(trim(n.text), false);
    if (!n.children.empty())
    {
        out += "\n";
        for (auto& c : n.children)
            writeNode(out, *c, depth + 1);
        out += ind;
    }
    out += "</" + n.name + ">\n";
}
}  // namespace

bool XmlDoc::parse(const std::string& source)
{
    root.reset();
    error.clear();
    // pugixml detects UTF-8/16/32 and ISO-8859-1 (from the <?xml encoding=...?> declaration) by itself and
    // converts everything to UTF-8 so Axmol can render it. windows-1252 is not known to pugixml; the game's
    // files only use the Latin-1 part of it, so read those as Latin-1.
    auto encoding = pugi::encoding_auto;
    if (lcase(source.substr(0, 200)).find("windows-1252") != std::string::npos)
        encoding = pugi::encoding_latin1;
    // parse_ws_pcdata keeps whitespace-only text, so XmlNode::text stays the same as before
    pugi::xml_document doc;
    const auto result = doc.load_buffer(source.data(), source.size(), pugi::parse_default | pugi::parse_ws_pcdata, encoding);
    if (!result)
    {
        const auto upto = std::string_view{source}.substr(0, std::min<size_t>((size_t)result.offset, source.size()));
        error = std::format("{} (line {}, byte {})", result.description(), std::ranges::count(upto, '\n') + 1, result.offset);
        return false;
    }
    const auto element = doc.document_element();
    if (!element)
    {
        error = "no root element";
        return false;
    }
    root = std::make_unique<XmlNode>();
    copyElement(element, *root);
    return true;
}

bool XmlDoc::load(const std::string& path)
{
    auto data = readFile(path);
    if (!data)
    {
        error = "cannot open " + path;
        return false;
    }
    return parse(*data);
}

std::string XmlDoc::serialize() const
{
    std::string out = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    if (root)
        writeNode(out, *root, 0);
    return out;
}

bool XmlDoc::save(const std::string& path) const
{
    return writeFile(path, serialize());
}

long long val(const std::string& s)
{
    size_t i = 0;
    while (i < s.size() && std::isspace((unsigned char)s[i]))
        ++i;
    if (i < s.size() && s[i] == '$')
        return std::strtoll(s.c_str() + i + 1, nullptr, 16);
    return std::strtoll(s.c_str() + i, nullptr, 10);
}

std::string str(long long v)
{
    return std::to_string(v);
}

}  // namespace pb
