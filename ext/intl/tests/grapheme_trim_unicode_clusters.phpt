--TEST--
grapheme_trim(), grapheme_ltrim(), grapheme_rtrim() with Unicode clusters and canonical equivalence
--EXTENSIONS--
intl
--FILE--
<?php

// Canonical equivalence (NFC/NFD): "ähä" with mixed forms
var_dump(grapheme_trim("a\u{0308}h\u{00E4}", ["\u{00E4}"]));
var_dump(grapheme_trim("a\u{0308}h\u{00E4}", ["a\u{0308}"]));

// Untrimmed body keeps its original bytes (not normalized to NFC)
var_dump(bin2hex(grapheme_trim("a\u{0308}e\u{0301}\u{00E4}", ["\u{00E4}"])));

// Combining cluster must not be split by base or combining mark alone
var_dump(bin2hex(grapheme_trim("e\u{0301}abc", ["e"])));
var_dump(bin2hex(grapheme_trim("e\u{0301}abc", ["\u{0301}"])));
var_dump(grapheme_trim("e\u{0301}abc", ["e\u{0301}"]));
var_dump(grapheme_trim("e\u{0301}abc", ["\u{00E9}"]));
var_dump(grapheme_trim("\u{00E9}abc", ["e\u{0301}"]));

// Multi-combining marks & canonical combining order (Vietnamese)
var_dump(grapheme_trim("e\u{0302}\u{0323}x\u{1EC7}", ["e\u{0323}\u{0302}"]));
var_dump(grapheme_trim("e\u{0323}\u{0302}x\u{00EA}\u{0323}", ["\u{1EC7}"]));
var_dump(grapheme_trim("a\u{0301}\u{0327}x", ["a\u{0301}"]) === "a\u{0301}\u{0327}x");
var_dump(grapheme_trim("a\u{0301}\u{0327}x", ["a\u{0327}\u{0301}"]));

// Hangul Jamo L+V+T canonically equivalent to precomposed syllable
var_dump(grapheme_trim("\u{1100}\u{1161}\u{11A8}x\u{AC01}", ["\u{AC01}"]));
var_dump(grapheme_trim("\u{AC01}x\u{1100}\u{1161}\u{11A8}", ["\u{1100}\u{1161}\u{11A8}"]));

// Singleton canonical decompositions (Unicode C6)
var_dump(grapheme_trim("\u{2126}x\u{03A9}", ["\u{03A9}"]));
var_dump(grapheme_trim("\u{2000}x\u{2002}", ["\u{2002}"]));

// Compatibility-only or collation-only pairs must NOT match
var_dump(grapheme_trim("\u{00A0}x", [" "]) === "\u{00A0}x");
var_dump(grapheme_trim("\u{FF21}abc", ["A"]) === "\u{FF21}abc");
var_dump(grapheme_trim("\u{FF21}abc\u{FF21}", ["\u{FF21}"]));
var_dump(grapheme_trim("\x01x", ["\x00"]) === "\x01x");
var_dump(grapheme_trim("\u{200B}x", ["\x00"]) === "\u{200B}x");
$heartVS = "\u{2764}\u{FE0F}";
var_dump(grapheme_trim($heartVS . "x", ["\u{2764}"]) === $heartVS . "x");
var_dump(grapheme_trim($heartVS . "x" . $heartVS, [$heartVS]));

// Keycap emoji sequence must not be split
$keycap1 = "1\u{FE0F}\u{20E3}";
var_dump(grapheme_trim($keycap1 . "abc", ["1"]) === $keycap1 . "abc");
var_dump(grapheme_trim($keycap1 . "abc" . $keycap1, [$keycap1]));

// Long combining mark chain (> 64 UTF-16 code units: exercises heap fallback)
$zalgoA = "a" . str_repeat("\u{0301}", 80);
$zalgoB = "a" . str_repeat("\u{0301}", 79) . "\u{0327}";
$zalgoBSwapped = "a\u{0327}" . str_repeat("\u{0301}", 79);
var_dump(grapheme_trim($zalgoA . "ok" . $zalgoA, [$zalgoA]));
var_dump(grapheme_trim($zalgoB . "ok" . $zalgoBSwapped, [$zalgoB]));

// Whitespace + combining mark is a single non-whitespace cluster
var_dump(grapheme_trim(" \u{0301}abc") === " \u{0301}abc");
var_dump(grapheme_trim("abc \u{0301}") === "abc \u{0301}");
var_dump(grapheme_trim("  \u{0301}abc") === " \u{0301}abc");

// Emoji with skin-tone modifier
$thumbsMedium = "\u{1F44D}\u{1F3FD}";
var_dump(grapheme_trim($thumbsMedium . "abc", ["\u{1F44D}"]) === $thumbsMedium . "abc");
var_dump(grapheme_trim($thumbsMedium . "abc", ["\u{1F3FD}"]) === $thumbsMedium . "abc");
var_dump(grapheme_trim($thumbsMedium . "abc" . $thumbsMedium, [$thumbsMedium]));

// Emoji ZWJ sequences
$family = "\u{1F468}\u{200D}\u{1F469}\u{200D}\u{1F467}";
var_dump(grapheme_trim($family . "abc", ["\u{1F468}"]) === $family . "abc");
var_dump(grapheme_trim("abc" . $family, ["\u{1F467}"]) === "abc" . $family);
var_dump(grapheme_trim($family . "abc" . $family, [$family]));

$technologist = "\u{1F469}\u{200D}\u{1F4BB}";
var_dump(grapheme_trim($technologist . "abc", ["\u{1F469}"]) === $technologist . "abc");
var_dump(grapheme_trim($technologist . "abc" . $technologist, [$technologist]));

// Regional Indicators: reversed flag pair (Sweden vs Spain) and boundary shift (Singapore + Brazil)
$flagES = "\u{1F1EA}\u{1F1F8}";
$flagSE = "\u{1F1F8}\u{1F1EA}";
$flagSG = "\u{1F1F8}\u{1F1EC}";
$flagBR = "\u{1F1E7}\u{1F1F7}";
var_dump(grapheme_trim($flagSE . "abc" . $flagSE, [$flagES]) === $flagSE . "abc" . $flagSE);
var_dump(grapheme_trim($flagSG . $flagBR . "abc", [$flagES]) === $flagSG . $flagBR . "abc");

// Regional Indicators (pairs and odd/even full-string context)
$riV = "\u{1F1FB}";
$riN = "\u{1F1F3}";
$flagVN = $riV . $riN;
var_dump(grapheme_trim($flagVN . "abc", [$riV]) === $flagVN . "abc");
var_dump(grapheme_trim("abc" . $flagVN, [$riN]) === "abc" . $flagVN);
var_dump(grapheme_trim($flagVN . "abc" . $flagVN, [$flagVN]));

// Odd run of 3 Regional Indicators: ["VN", "V"]
$threeRI = $riV . $riN . $riV;
var_dump(grapheme_rtrim($threeRI, [$riV]) === $flagVN);
var_dump(grapheme_rtrim($threeRI, [$riN . $riV]) === $threeRI);
var_dump(grapheme_ltrim($threeRI, [$flagVN]) === $riV);

// Even run of 4 Regional Indicators: ["VN", "VN"]
$fourRI = $flagVN . $flagVN;
var_dump(grapheme_rtrim($fourRI, [$riV]) === $fourRI);
var_dump(grapheme_rtrim($fourRI, [$riN]) === $fourRI);
var_dump(grapheme_rtrim($fourRI, [$flagVN]));

?>
--EXPECT--
string(1) "h"
string(1) "h"
string(6) "65cc81"
string(12) "65cc81616263"
string(12) "65cc81616263"
string(3) "abc"
string(3) "abc"
string(3) "abc"
string(1) "x"
string(1) "x"
bool(true)
string(1) "x"
string(1) "x"
string(1) "x"
string(1) "x"
string(1) "x"
bool(true)
bool(true)
string(3) "abc"
bool(true)
bool(true)
bool(true)
string(1) "x"
bool(true)
string(3) "abc"
string(2) "ok"
string(2) "ok"
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
string(3) "abc"
bool(true)
bool(true)
string(3) "abc"
bool(true)
string(3) "abc"
bool(true)
bool(true)
bool(true)
bool(true)
string(3) "abc"
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
string(0) ""
