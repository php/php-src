--TEST--
grapheme_*pos() with an offset inside a contraction
--EXTENSIONS--
intl
--FILE--
<?php
// In the root collation a Thai prevowel and the next consonant form one
// contraction, but two graphemes.
echo "=== No match before the offset ===\n";
var_dump(grapheme_strpos("เกเก", "เก", 1));
var_dump(grapheme_stripos("เกเก", "เก", 1));
var_dump(grapheme_strpos("เกเก", "เก", -3));
var_dump(grapheme_strpos("และและ", "และ", 1));

echo "=== Negative offsets do not loop forever ===\n";
var_dump(grapheme_strrpos("เกเกเกé", "เก", -2));
var_dump(grapheme_strripos("เกเกเกé", "เก", -2));
var_dump(grapheme_strrpos("เกเกเกé", "เก", -4));
var_dump(grapheme_strrpos("เรา", "เรา", -1));

echo "=== A match overlapping the skipped one is found ===\n";
var_dump(grapheme_strpos("เกเกเก", "เกเก", 1));
var_dump(grapheme_stripos("เกเกเก", "เกเก", 1));
var_dump(grapheme_strrpos("เกเกเก", "เกเก", -1));
var_dump(grapheme_strripos("เกเกเก", "เกเก", -1));
?>
--EXPECT--
=== No match before the offset ===
int(2)
int(2)
int(2)
int(3)
=== Negative offsets do not loop forever ===
int(4)
int(4)
int(2)
int(0)
=== A match overlapping the skipped one is found ===
int(2)
int(2)
int(2)
int(2)
