--TEST--
grapheme_*pos() and grapheme_strstr() honour $locale for ASCII strings
--EXTENSIONS--
intl
--FILE--
<?php
echo "=== Turkish: I is not the uppercase of i ===\n";
var_dump(grapheme_stripos("TITLE", "title"));
var_dump(grapheme_stripos("TITLE", "title", 0, "tr"));
var_dump(grapheme_stristr("TITLE", "title", false, "tr"));
var_dump(grapheme_strripos("TITLE", "title", 0, "tr"));
var_dump(grapheme_stripos("TITLE", "tıtle", 0, "tr"));
var_dump(grapheme_stripos("xTITLE", "title", 1, "tr"));
var_dump(grapheme_strripos("TITLEx", "title", -1, "tr"));

echo "=== Primary strength ignores case ===\n";
var_dump(grapheme_strpos("ABC", "abc"));
var_dump(grapheme_strpos("ABC", "abc", 0, "en-u-ks-level1"));
var_dump(grapheme_strrpos("ABC", "abc", 0, "en-u-ks-level1"));
var_dump(grapheme_strstr("xABC", "abc", false, "en-u-ks-level1"));
var_dump(grapheme_strstr("xABC", "abc", true, "en-u-ks-level1"));

echo "=== Danish: aa is one letter ===\n";
var_dump(grapheme_strpos("haaret", "a"));
var_dump(grapheme_strpos("haaret", "a", 0, "da"));
var_dump(grapheme_strrpos("haaret", "a", 0, "da"));

echo "=== Danish: no match before an offset inside \"aa\" ===\n";
foreach (["aa aa", "aa aaé"] as $haystack) {
    var_dump(grapheme_strpos($haystack, "aa", 1, "da"));
    var_dump(grapheme_stripos($haystack, "aa", 1, "da"));
}
var_dump(grapheme_strpos("aa aa", "aa", -4, "da"));
var_dump(grapheme_strpos("aa aa", "aa", -5, "da"));
var_dump(grapheme_strrpos("aaa", "aa", -1, "da"));
var_dump(grapheme_strripos("aaa", "aa", -1, "da"));

echo "=== Characters the collation ignores, as for non-ASCII input ===\n";
foreach (["a\0b", "a\0bé"] as $haystack) {
    var_dump(grapheme_strpos($haystack, "ab", 0, "root"));
}
$text = "a\0b";
var_dump(grapheme_strstr($text, "ab"));
var_dump(grapheme_strstr($text, "ab", locale: "root") === $text);

echo "=== Numeric collation is turned off for the search ===\n";
var_dump(grapheme_strpos("abc", "b", 0, "en-u-kn-true"));
var_dump(grapheme_strpos("abcé", "b", 0, "en-u-kn-true"));
var_dump(grapheme_stripos("ABC", "b", 0, "en-u-kn-true"));
var_dump(grapheme_strrpos("a10a10", "10", 0, "en-u-kn-true"));
var_dump(grapheme_strstr("x01", "1", false, "en-u-kn-true"));

echo "=== A locale without ASCII tailoring gives the same result ===\n";
var_dump(grapheme_strpos("ABC", "abc", 0, "en"));
var_dump(grapheme_stripos("ABC", "abc", 0, "en"));

echo "=== Same result with a non-ASCII character elsewhere ===\n";
foreach (["TITLE", "TITLEé"] as $haystack) {
    var_dump(grapheme_stripos($haystack, "title", 0, "tr"));
}
foreach (["ABC", "ABCé"] as $haystack) {
    var_dump(grapheme_strpos($haystack, "abc", 0, "en-u-ks-level1"));
}

echo "=== Invalid locale ===\n";
$invalid = "defaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
var_dump(grapheme_strpos("abc", "abc", 0, $invalid));
var_dump(intl_get_error_message());
var_dump(grapheme_stripos("abc", "abc", 0, $invalid));
var_dump(grapheme_strrpos("abc", "abc", 0, $invalid));
var_dump(grapheme_strripos("abc", "abc", 0, $invalid));
var_dump(grapheme_strstr("abc", "abc", false, $invalid));
?>
--EXPECT--
=== Turkish: I is not the uppercase of i ===
int(0)
bool(false)
bool(false)
bool(false)
int(0)
bool(false)
bool(false)
=== Primary strength ignores case ===
bool(false)
int(0)
int(0)
string(3) "ABC"
string(1) "x"
=== Danish: aa is one letter ===
int(1)
bool(false)
bool(false)
=== Danish: no match before an offset inside "aa" ===
int(3)
int(3)
int(3)
int(3)
int(3)
int(0)
int(0)
int(0)
=== Characters the collation ignores, as for non-ASCII input ===
int(0)
int(0)
bool(false)
bool(true)
=== Numeric collation is turned off for the search ===
int(1)
int(1)
int(1)
int(4)
string(1) "1"
=== A locale without ASCII tailoring gives the same result ===
bool(false)
int(0)
=== Same result with a non-ASCII character elsewhere ===
bool(false)
bool(false)
int(0)
int(0)
=== Invalid locale ===
bool(false)
string(73) "grapheme_strpos(): Error creating search object: U_ILLEGAL_ARGUMENT_ERROR"
bool(false)
bool(false)
bool(false)
bool(false)
