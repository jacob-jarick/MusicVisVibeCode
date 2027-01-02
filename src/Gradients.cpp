#include "Gradients.h"
#include <windows.h>
#include <shlobj.h>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {

using DirectX::XMFLOAT4;

// ---------------------------------------------------------------------------
// Minimal JSON reader: enough for gradients.json, with line/column error text
// ---------------------------------------------------------------------------

struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    std::string str;
    bool boolean = false;
    std::vector<JsonValue> array;
    std::vector<std::pair<std::string, JsonValue>> object;
};

class JsonParser {
public:
    explicit JsonParser(const std::string& text) : m_text(text) {}

    bool Parse(JsonValue& out) {
        SkipWhitespace();
        if (!ParseValue(out)) return false;
        SkipWhitespace();
        if (m_pos < m_text.size()) return Fail("unexpected characters after the end of the JSON value");
        return true;
    }

    const std::string& GetError() const { return m_error; }

private:
    const std::string& m_text;
    size_t m_pos = 0;
    std::string m_error;

    bool Fail(const std::string& message) {
        if (m_error.empty()) {
            int line = 1;
            int column = 1;
            for (size_t i = 0; i < m_pos && i < m_text.size(); i++) {
                if (m_text[i] == '\n') { line++; column = 1; } else { column++; }
            }
            m_error = "line " + std::to_string(line) + ", column " + std::to_string(column) + ": " + message;
        }
        return false;
    }

    void SkipWhitespace() {
        while (m_pos < m_text.size() && (m_text[m_pos] == ' ' || m_text[m_pos] == '\t' ||
                                         m_text[m_pos] == '\n' || m_text[m_pos] == '\r')) {
            m_pos++;
        }
    }

    bool MatchLiteral(const char* literal) {
        size_t length = strlen(literal);
        if (m_text.compare(m_pos, length, literal) == 0) {
            m_pos += length;
            return true;
        }
        return false;
    }

    bool ParseValue(JsonValue& out) {
        SkipWhitespace();
        if (m_pos >= m_text.size()) return Fail("unexpected end of file");
        char c = m_text[m_pos];
        if (c == '{') return ParseObject(out);
        if (c == '[') return ParseArray(out);
        if (c == '"') { out.type = JsonValue::Type::String; return ParseString(out.str); }
        if (c == '-' || (c >= '0' && c <= '9')) return ParseNumber(out);
        if (MatchLiteral("true")) { out.type = JsonValue::Type::Bool; out.boolean = true; return true; }
        if (MatchLiteral("false")) { out.type = JsonValue::Type::Bool; out.boolean = false; return true; }
        if (MatchLiteral("null")) { out.type = JsonValue::Type::Null; return true; }
        return Fail(std::string("unexpected character '") + c + "'");
    }

    bool ParseString(std::string& out) {
        if (m_pos >= m_text.size() || m_text[m_pos] != '"') return Fail("expected a quoted string");
        m_pos++;
        out.clear();
        while (m_pos < m_text.size()) {
            char c = m_text[m_pos++];
            if (c == '"') return true;
            if (c == '\\') {
                if (m_pos >= m_text.size()) return Fail("unfinished escape sequence in string");
                char e = m_text[m_pos++];
                switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        if (m_pos + 4 > m_text.size()) return Fail("unfinished \\u escape in string");
                        unsigned value = 0;
                        for (int i = 0; i < 4; i++) {
                            char h = m_text[m_pos + i];
                            value <<= 4;
                            if (h >= '0' && h <= '9') value |= (unsigned)(h - '0');
                            else if (h >= 'a' && h <= 'f') value |= (unsigned)(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') value |= (unsigned)(h - 'A' + 10);
                            else return Fail("invalid \\u escape in string");
                        }
                        m_pos += 4;
                        // Gradient names only need plain ASCII; anything else becomes '?'
                        out += (value < 0x80) ? (char)value : '?';
                        break;
                    }
                    default: return Fail(std::string("invalid escape sequence '\\") + e + "' in string");
                }
            } else if ((unsigned char)c < 0x20) {
                return Fail("control character in string");
            } else {
                out += c;
            }
        }
        return Fail("unterminated string");
    }

    bool ParseNumber(JsonValue& out) {
        if (m_text[m_pos] == '-') m_pos++;
        if (m_pos >= m_text.size() || m_text[m_pos] < '0' || m_text[m_pos] > '9') return Fail("invalid number");
        while (m_pos < m_text.size() && strchr(".eE+-0123456789", m_text[m_pos]) != nullptr) m_pos++;
        out.type = JsonValue::Type::Number;
        return true;
    }

    bool ParseArray(JsonValue& out) {
        out.type = JsonValue::Type::Array;
        m_pos++;  // '['
        SkipWhitespace();
        if (m_pos < m_text.size() && m_text[m_pos] == ']') { m_pos++; return true; }
        while (true) {
            JsonValue item;
            if (!ParseValue(item)) return false;
            out.array.push_back(std::move(item));
            SkipWhitespace();
            if (m_pos >= m_text.size()) return Fail("unterminated array");
            if (m_text[m_pos] == ',') { m_pos++; continue; }
            if (m_text[m_pos] == ']') { m_pos++; return true; }
            return Fail("expected ',' or ']' in array");
        }
    }

    bool ParseObject(JsonValue& out) {
        out.type = JsonValue::Type::Object;
        m_pos++;  // '{'
        SkipWhitespace();
        if (m_pos < m_text.size() && m_text[m_pos] == '}') { m_pos++; return true; }
        while (true) {
            SkipWhitespace();
            std::string key;
            if (!ParseString(key)) return false;
            SkipWhitespace();
            if (m_pos >= m_text.size() || m_text[m_pos] != ':') return Fail("expected ':' after object key");
            m_pos++;
            JsonValue value;
            if (!ParseValue(value)) return false;
            out.object.emplace_back(std::move(key), std::move(value));
            SkipWhitespace();
            if (m_pos >= m_text.size()) return Fail("unterminated object");
            if (m_text[m_pos] == ',') { m_pos++; continue; }
            if (m_text[m_pos] == '}') { m_pos++; return true; }
            return Fail("expected ',' or '}' in object");
        }
    }

};

// Finds an object member by key (the first one wins if a key is repeated)
const JsonValue* FindMember(const JsonValue& object, const std::string& key) {
    for (const auto& member : object.object) {
        if (member.first == key) return &member.second;
    }
    return nullptr;
}

// "#RRGGBB" only (case-insensitive)
bool ParseHexColor(const std::string& text, XMFLOAT4& color) {
    if (text.size() != 7 || text[0] != '#') return false;
    unsigned value = 0;
    for (int i = 1; i < 7; i++) {
        char h = text[i];
        value <<= 4;
        if (h >= '0' && h <= '9') value |= (unsigned)(h - '0');
        else if (h >= 'a' && h <= 'f') value |= (unsigned)(h - 'a' + 10);
        else if (h >= 'A' && h <= 'F') value |= (unsigned)(h - 'A' + 10);
        else return false;
    }
    color = { ((value >> 16) & 0xFF) / 255.0f, ((value >> 8) & 0xFF) / 255.0f, (value & 0xFF) / 255.0f, 1.0f };
    return true;
}

// Validates the parsed JSON and turns it into gradients. error says exactly what is wrong.
bool BuildGradients(const JsonValue& root, std::vector<Gradient>& out, std::string& error) {
    if (root.type != JsonValue::Type::Object) {
        error = "the top level must be an object like { \"gradients\": [ ... ] }";
        return false;
    }
    const JsonValue* list = FindMember(root, "gradients");
    if (!list) {
        error = "no \"gradients\" list found";
        return false;
    }
    if (list->type != JsonValue::Type::Array) {
        error = "\"gradients\" must be a list";
        return false;
    }
    if (list->array.empty()) {
        error = "\"gradients\" is empty, need at least one gradient";
        return false;
    }

    out.clear();
    for (size_t g = 0; g < list->array.size(); g++) {
        const JsonValue& entry = list->array[g];
        std::string where = "gradients[" + std::to_string(g) + "]";
        if (entry.type != JsonValue::Type::Object) {
            error = where + " must be an object with a \"name\" and \"colors\"";
            return false;
        }
        const JsonValue* name = FindMember(entry, "name");
        if (!name || name->type != JsonValue::Type::String || name->str.empty()) {
            error = where + " needs a non-empty \"name\"";
            return false;
        }
        where += " (\"" + name->str + "\")";
        const JsonValue* colors = FindMember(entry, "colors");
        if (!colors || colors->type != JsonValue::Type::Array) {
            error = where + " needs a \"colors\" list";
            return false;
        }
        if (colors->array.empty()) {
            error = where + " has no colors in \"colors\"";
            return false;
        }
        Gradient gradient;
        gradient.name = name->str;
        for (size_t c = 0; c < colors->array.size(); c++) {
            const JsonValue& value = colors->array[c];
            XMFLOAT4 color;
            if (value.type != JsonValue::Type::String) {
                error = where + " color " + std::to_string(c) + " is not a string, expected \"#RRGGBB\"";
                return false;
            }
            if (!ParseHexColor(value.str, color)) {
                error = where + " color " + std::to_string(c) + " \"" + value.str + "\" is not a #RRGGBB hex code";
                return false;
            }
            gradient.colors.push_back(color);
        }
        const JsonValue* loop = FindMember(entry, "loop");
        if (loop) {
            if (loop->type != JsonValue::Type::Bool) {
                error = where + " \"loop\" must be true or false";
                return false;
            }
            gradient.loop = loop->boolean;
        }
        const JsonValue* peak = FindMember(entry, "peakColor");
        if (peak) {
            if (peak->type != JsonValue::Type::String || !ParseHexColor(peak->str, gradient.peakColor)) {
                error = where + " \"peakColor\" is not a #RRGGBB hex code";
                return false;
            }
            gradient.hasPeakColor = true;
        }
        // Close the loop so a colour cycle never snaps at the wrap point
        gradient.written = gradient.colors.size();
        bool closed = gradient.colors.size() > 1 &&
                      gradient.colors.front().x == gradient.colors.back().x &&
                      gradient.colors.front().y == gradient.colors.back().y &&
                      gradient.colors.front().z == gradient.colors.back().z;
        if (!closed) gradient.colors.push_back(gradient.colors.front());
        out.push_back(std::move(gradient));
    }
    return true;
}

// ---------------------------------------------------------------------------
// Paths
// ---------------------------------------------------------------------------

// ~/.musicvibecode, the same folder as config.txt
std::filesystem::path GetUserDirectory() {
    WCHAR path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, 0, path))) {
        return std::filesystem::path(path) / L".musicvibecode";
    }
    return std::filesystem::path(L".musicvibecode");
}

// The default gradients.json that ships with the app: next to the exe, else the working directory
std::filesystem::path GetDefaultPath() {
    WCHAR buffer[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, buffer, MAX_PATH);
    std::error_code ec;
    if (length > 0 && length < MAX_PATH) {
        std::filesystem::path candidate = std::filesystem::path(buffer).parent_path() / L"gradients.json";
        if (std::filesystem::exists(candidate, ec)) return candidate;
    }
    return std::filesystem::current_path() / L"gradients.json";
}

// Reads, parses and validates one gradients.json. error says exactly what is wrong.
bool ParseFile(const std::filesystem::path& path, std::vector<Gradient>& out, std::string& error) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        error = "could not open the file";
        return false;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string text = buffer.str();
    if (text.empty()) {
        error = "the file is empty";
        return false;
    }
    // VS Code can save a UTF-8 BOM, ignore it
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB &&
        (unsigned char)text[2] == 0xBF) {
        text.erase(0, 3);
    }

    JsonValue root;
    JsonParser parser(text);
    if (!parser.Parse(root)) {
        error = parser.GetError();
        return false;
    }
    return BuildGradients(root, out, error);
}

}  // namespace

namespace {
    // Blends through the first 'count' colours, t in [0,1]
    DirectX::XMFLOAT4 Blend(const std::vector<DirectX::XMFLOAT4>& colors, size_t count, float t) {
        if (colors.empty()) return { 1.0f, 1.0f, 1.0f, 1.0f };
        if (count < 2) return colors[0];

        float scaled = t * (float)(count - 1);
        size_t index = (size_t)scaled;
        if (index > count - 2) index = count - 2;
        float blend = scaled - (float)index;

        const DirectX::XMFLOAT4& a = colors[index];
        const DirectX::XMFLOAT4& b = colors[index + 1];
        return { a.x + (b.x - a.x) * blend, a.y + (b.y - a.y) * blend, a.z + (b.z - a.z) * blend, 1.0f };
    }
}

DirectX::XMFLOAT4 Gradient::Cycle(float t) const {
    return Blend(colors, colors.size(), t - floorf(t));
}

DirectX::XMFLOAT4 Gradient::Sample(float t) const {
    if (loop) return Cycle(t);
    return Blend(colors, written, t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t));
}

void GradientLibrary::Warn(const std::string& message) {
    m_warnings.push_back(message);
    std::cout << "WARNING gradients.json: " << message << std::endl;
}

bool GradientLibrary::Load() {
    namespace fs = std::filesystem;
    m_gradients.clear();
    m_warnings.clear();

    fs::path userDir = GetUserDirectory();
    fs::path userPath = userDir / L"gradients.json";
    fs::path defaultPath = GetDefaultPath();

    std::error_code ec;
    fs::create_directories(userDir, ec);

    // 1. Use the user's copy (the one they edit in VS Code)
    if (fs::exists(userPath, ec)) {
        std::vector<Gradient> loaded;
        std::string error;
        if (ParseFile(userPath, loaded, error)) {
            m_gradients = std::move(loaded);
            std::cout << "Gradients loaded from " << userPath.u8string() << " (" << m_gradients.size() << ")" << std::endl;
            return true;
        }
        Warn("the user copy at " + userPath.u8string() + " is broken: " + error);
    } else {
        Warn("no user copy at " + userPath.u8string());
    }

    // 2. Repair the user copy from the app's default file
    if (fs::exists(defaultPath, ec)) {
        std::vector<Gradient> loaded;
        std::string error;
        if (ParseFile(defaultPath, loaded, error)) {
            if (CopyFileW(defaultPath.c_str(), userPath.c_str(), FALSE)) {
                Warn("copied the app default over the user copy: " + userPath.u8string());
            } else {
                std::error_code copyError(GetLastError(), std::system_category());
                Warn("could not write the user copy (" + copyError.message() + "), using the app default from memory");
            }
            m_gradients = std::move(loaded);
            return true;
        }
        Warn("the app default at " + defaultPath.u8string() + " is broken: " + error);
    } else {
        Warn("the app default is missing: " + defaultPath.u8string());
    }

    // 3. Last resort: one simple built-in gradient
    Gradient fallback;
    fallback.name = "Default";
    fallback.colors = { { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f } };
    m_gradients.push_back(std::move(fallback));
    Warn("using the built-in white gradient instead");
    return false;
}

std::string GradientLibrary::GetName(int index) const {
    if (index < 0 || index >= (int)m_gradients.size()) return "Plain White";
    return m_gradients[index].name;
}
