#include "html_parser.h"

// ============================================================
// Main Conversion: HTML → Plain Text
// ============================================================

String HtmlParser::toPlainText(const String& html) {
    if (html.length() == 0) return "";

    String result = html;

    // Step 1: Replace block-level tags with newlines
    result = replaceBlockTags(result);

    // Step 2: Decode HTML entities
    result = decodeEntities(result);

    // Step 3: Strip all remaining HTML tags
    result = stripTags(result);

    // Step 4: Clean up excessive whitespace
    // Remove leading/trailing whitespace
    result.trim();

    // Collapse multiple consecutive newlines into max 2
    String cleaned = "";
    int newlineCount = 0;
    for (unsigned int i = 0; i < result.length(); i++) {
        char c = result.charAt(i);
        if (c == '\n') {
            newlineCount++;
            if (newlineCount <= 2) {
                cleaned += c;
            }
        } else {
            newlineCount = 0;
            cleaned += c;
        }
    }

    return cleaned;
}

// ============================================================
// Extract First Image Path
// ============================================================

String HtmlParser::extractFirstImagePath(const String& html) {
    // Look for <img src="..." or <img src='...'
    int imgPos = html.indexOf("<img ");
    if (imgPos < 0) imgPos = html.indexOf("<IMG ");
    if (imgPos < 0) return "";

    int srcPos = html.indexOf("src=", imgPos);
    if (srcPos < 0) return "";
    srcPos += 4; // skip "src="

    // Determine quote character
    char quote = html.charAt(srcPos);
    if (quote == '"' || quote == '\'') {
        srcPos++; // skip opening quote
        int endPos = html.indexOf(quote, srcPos);
        if (endPos < 0) return "";
        return html.substring(srcPos, endPos);
    }

    // No quotes - read until space or >
    int endPos = srcPos;
    while (endPos < (int)html.length()) {
        char c = html.charAt(endPos);
        if (c == ' ' || c == '>' || c == '\t') break;
        endPos++;
    }
    return html.substring(srcPos, endPos);
}

// ============================================================
// Replace Block-Level Tags with Newlines
// ============================================================

String HtmlParser::replaceBlockTags(const String& text) {
    String result = text;

    // Self-closing <br> variants
    result = replaceTagCI(result, "<br>", "", "\n");
    result = replaceTagCI(result, "<br/>", "", "\n");
    result = replaceTagCI(result, "<br />", "", "\n");

    // Block elements
    result = replaceTagCI(result, "</div>", "", "\n");
    result = replaceTagCI(result, "</p>", "", "\n");
    result = replaceTagCI(result, "</li>", "", "\n");
    result = replaceTagCI(result, "</tr>", "", "\n");
    result = replaceTagCI(result, "<hr>", "", "\n───────────────\n");
    result = replaceTagCI(result, "<hr/>", "", "\n───────────────\n");
    result = replaceTagCI(result, "<hr />", "", "\n───────────────\n");

    return result;
}

// ============================================================
// Decode HTML Entities
// ============================================================

String HtmlParser::decodeEntities(const String& text) {
    String result = text;

    result.replace("&nbsp;", " ");
    result.replace("&lt;", "<");
    result.replace("&gt;", ">");
    result.replace("&amp;", "&");
    result.replace("&quot;", "\"");
    result.replace("&apos;", "'");
    result.replace("&#39;", "'");
    result.replace("&mdash;", "—");
    result.replace("&ndash;", "–");
    result.replace("&hellip;", "...");
    result.replace("&laquo;", "«");
    result.replace("&raquo;", "»");
    result.replace("&bull;", "•");
    result.replace("&middot;", "·");

    // Numeric entities (handle a few common ones)
    result.replace("&#160;", " ");   // non-breaking space
    result.replace("&#8203;", "");   // zero-width space

    return result;
}

// ============================================================
// Strip All HTML Tags
// ============================================================

String HtmlParser::stripTags(const String& text) {
    String result = "";
    result.reserve(text.length());

    bool inTag = false;
    for (unsigned int i = 0; i < text.length(); i++) {
        char c = text.charAt(i);
        if (c == '<') {
            inTag = true;
        } else if (c == '>') {
            inTag = false;
        } else if (!inTag) {
            result += c;
        }
    }

    return result;
}

// ============================================================
// Case-Insensitive Tag Replacement
// ============================================================

String HtmlParser::replaceTagCI(const String& text, const String& openTag,
                                 const String& closeTag, const String& replacement) {
    String result = text;
    String lowerResult = result;
    lowerResult.toLowerCase();

    String lowerTag = openTag;
    lowerTag.toLowerCase();

    // Replace all occurrences
    int pos = 0;
    while (true) {
        String lowerSearch = result;
        lowerSearch.toLowerCase();
        int found = lowerSearch.indexOf(lowerTag, pos);
        if (found < 0) break;

        result = result.substring(0, found) + replacement +
                 result.substring(found + openTag.length());
        pos = found + replacement.length();
    }

    return result;
}
