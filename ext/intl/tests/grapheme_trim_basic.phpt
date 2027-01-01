--TEST--
grapheme_trim(), grapheme_ltrim(), grapheme_rtrim() basic functionality and default trimming set
--EXTENSIONS--
intl
--FILE--
<?php

// Basic default trimming
var_dump(grapheme_trim("  hello  "));
var_dump(grapheme_ltrim("  hello  "));
var_dump(grapheme_rtrim("  hello  "));

// Empty and unchanged strings
var_dump(grapheme_trim(""));
var_dump(grapheme_ltrim(""));
var_dump(grapheme_rtrim(""));
var_dump(grapheme_trim("   \t\r\n  "));
var_dump(grapheme_trim("hello"));
var_dump(grapheme_trim("hello", []));
var_dump(grapheme_ltrim("hello", []));
var_dump(grapheme_rtrim("hello", []));
var_dump(grapheme_trim("", []));

// Named arguments
var_dump(grapheme_trim(characters: ["x"], string: "xxhelloxx"));

// Associative keys, duplicate elements, and references in $characters
$ref = "b";
var_dump(grapheme_trim("ababhellobaba", ['k1' => "a", 'k2' => &$ref, 'k3' => "a"]));
var_dump(grapheme_ltrim("ababhellobaba", ["a", "b"]));
var_dump(grapheme_rtrim("ababhellobaba", ["a", "b"]));

// Composing from grapheme_str_split()
var_dump(grapheme_trim("xxhelloyy", grapheme_str_split("xy")));

// All 27 default trimming clusters individually
$defaultClusters = [
    "\x00",       // U+0000
    "\t",         // U+0009
    "\n",         // U+000A
    "\v",         // U+000B
    "\f",         // U+000C
    "\r",         // U+000D
    "\r\n",       // U+000D U+000A (CRLF)
    " ",          // U+0020
    "\u{0085}",   // NEL
    "\u{00A0}",   // NBSP
    "\u{1680}",   // Ogham Space Mark
    "\u{2000}",
    "\u{2001}",
    "\u{2002}",
    "\u{2003}",
    "\u{2004}",
    "\u{2005}",
    "\u{2006}",
    "\u{2007}",
    "\u{2008}",
    "\u{2009}",
    "\u{200A}",
    "\u{2028}",   // Line Separator
    "\u{2029}",   // Paragraph Separator
    "\u{202F}",   // Narrow No-Break Space
    "\u{205F}",   // Medium Mathematical Space
    "\u{3000}",   // Ideographic Space
];

$allOk = true;
foreach ($defaultClusters as $idx => $cluster) {
    $s = $cluster . $cluster . "mid" . $cluster . $cluster;
    if (grapheme_trim($s) !== "mid") {
        echo "FAIL trim idx=$idx\n";
        $allOk = false;
    }
    if (grapheme_ltrim($s) !== "mid" . $cluster . $cluster) {
        echo "FAIL ltrim idx=$idx\n";
        $allOk = false;
    }
    if (grapheme_rtrim($s) !== $cluster . $cluster . "mid") {
        echo "FAIL rtrim idx=$idx\n";
        $allOk = false;
    }
}
var_dump(count($defaultClusters), $allOk);

// Non-whitespace similar code points must NOT be trimmed by default
$nonDefault = ["\u{180E}", "\u{200B}", "\u{FEFF}", "\x01", "\x1F", "a"];
$nonDefaultOk = true;
foreach ($nonDefault as $ch) {
    if (grapheme_trim($ch . "x" . $ch) !== $ch . "x" . $ch) {
        echo "FAIL non-default\n";
        $nonDefaultOk = false;
    }
}
var_dump($nonDefaultOk);

?>
--EXPECT--
string(5) "hello"
string(7) "hello  "
string(7) "  hello"
string(0) ""
string(0) ""
string(0) ""
string(0) ""
string(5) "hello"
string(5) "hello"
string(5) "hello"
string(5) "hello"
string(0) ""
string(5) "hello"
string(5) "hello"
string(9) "hellobaba"
string(9) "ababhello"
string(5) "hello"
int(27)
bool(true)
bool(true)
