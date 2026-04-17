#ifndef _HTML_PARSER_H_
#define _HTML_PARSER_H_

#include <Arduino.h>

// ============================================================
// Lightweight HTML → Plain Text Converter
// Designed for ESP32 resource constraints.
// Handles common Anki card HTML tags.
// ============================================================

class HtmlParser {
public:
    // Convert HTML content to displayable plain text
    // Replaces <br>, <div>, <p> with newlines
    // Decodes HTML entities (&nbsp;, &lt;, etc.)
    // Strips all other tags
    static String toPlainText(const String& html);

    // Extract the first image path from HTML
    // Returns empty string if no <img> found
    static String extractFirstImagePath(const String& html);

private:
    // Replace HTML entities with their character equivalents
    static String decodeEntities(const String& text);

    // Strip all remaining HTML tags
    static String stripTags(const String& text);

    // Replace block-level tags with newlines
    static String replaceBlockTags(const String& text);

    // Case-insensitive tag replacement
    static String replaceTagCI(const String& text, const String& openTag,
                               const String& closeTag, const String& replacement);
};

#endif // _HTML_PARSER_H_
