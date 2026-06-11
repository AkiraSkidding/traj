#include "ConfigLoader.h"
#include <cstdio>
#include <cstdlib>

bool ConfigLoader::load(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        printf("  [!] Could not open %s, using defaults\n", filename.c_str());
        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();
    file.close();

    m_values.clear();

    size_t pos = 0;
    skipWhitespace(content, pos);
    if (pos < content.size() && content[pos] == '{') {
        pos++; // skip '{'
        parseObject(content, pos, "");
    }

    printf("  [+] Loaded %zu settings from %s\n", m_values.size(), filename.c_str());
    return true;
}

std::string ConfigLoader::getString(const std::string& key, const std::string& defaultVal) const {
    auto it = m_values.find(key);
    if (it != m_values.end()) return it->second;
    return defaultVal;
}

float ConfigLoader::getFloat(const std::string& key, float defaultVal) const {
    auto it = m_values.find(key);
    if (it != m_values.end()) {
        try { return std::stof(it->second); }
        catch (...) { return defaultVal; }
    }
    return defaultVal;
}

int ConfigLoader::getInt(const std::string& key, int defaultVal) const {
    auto it = m_values.find(key);
    if (it != m_values.end()) {
        try { return std::stoi(it->second); }
        catch (...) { return defaultVal; }
    }
    return defaultVal;
}

bool ConfigLoader::getBool(const std::string& key, bool defaultVal) const {
    auto it = m_values.find(key);
    if (it != m_values.end()) {
        return (it->second == "true" || it->second == "1");
    }
    return defaultVal;
}

bool ConfigLoader::hasKey(const std::string& key) const {
    return m_values.find(key) != m_values.end();
}

void ConfigLoader::dump() const {
    printf("  Config values:\n");
    for (const auto& [key, val] : m_values) {
        printf("    %s = %s\n", key.c_str(), val.c_str());
    }
}

void ConfigLoader::skipWhitespace(const std::string& s, size_t& pos) const {
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\n' || s[pos] == '\r')) {
        pos++;
    }
}

std::string ConfigLoader::parseString(const std::string& s, size_t& pos) const {
    if (pos >= s.size() || s[pos] != '"') return "";
    pos++; // skip opening quote
    std::string result;
    while (pos < s.size() && s[pos] != '"') {
        if (s[pos] == '\\' && pos + 1 < s.size()) {
            pos++; // skip backslash
            result += s[pos];
        } else {
            result += s[pos];
        }
        pos++;
    }
    if (pos < s.size()) pos++; // skip closing quote
    return result;
}

std::string ConfigLoader::parseValue(const std::string& s, size_t& pos) const {
    skipWhitespace(s, pos);
    if (pos >= s.size()) return "";

    // String
    if (s[pos] == '"') {
        return parseString(s, pos);
    }

    // Number, bool, null
    std::string result;
    while (pos < s.size() && s[pos] != ',' && s[pos] != '}' && s[pos] != ']'
           && s[pos] != ' ' && s[pos] != '\t' && s[pos] != '\n' && s[pos] != '\r') {
        result += s[pos];
        pos++;
    }
    return result;
}

void ConfigLoader::parseObject(const std::string& content, size_t& pos, const std::string& prefix) {
    while (pos < content.size()) {
        skipWhitespace(content, pos);
        if (pos >= content.size() || content[pos] == '}') {
            pos++; // skip '}'
            return;
        }

        // Skip comma
        if (content[pos] == ',') { pos++; continue; }

        // Parse key
        skipWhitespace(content, pos);
        if (content[pos] != '"') { pos++; continue; }
        std::string key = parseString(content, pos);

        // Skip colon
        skipWhitespace(content, pos);
        if (pos < content.size() && content[pos] == ':') pos++;
        skipWhitespace(content, pos);

        // Build full key path
        std::string fullKey = prefix.empty() ? key : (prefix + "." + key);

        if (pos < content.size() && content[pos] == '{') {
            // Nested object — recurse
            pos++; // skip '{'
            parseObject(content, pos, fullKey);
        } else if (pos < content.size() && content[pos] == '[') {
            // Array — skip for now (we don't use arrays in config)
            int depth = 1;
            pos++;
            while (pos < content.size() && depth > 0) {
                if (content[pos] == '[') depth++;
                else if (content[pos] == ']') depth--;
                pos++;
            }
        } else {
            // Value
            std::string value = parseValue(content, pos);
            m_values[fullKey] = value;
        }
    }
}
