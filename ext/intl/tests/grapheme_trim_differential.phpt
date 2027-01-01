--TEST--
grapheme_trim(), grapheme_ltrim(), grapheme_rtrim() differential test against grapheme_str_split() + Normalizer::FORM_C reference model
--EXTENSIONS--
intl
--FILE--
<?php

function reference_grapheme_trim(string $string, array $characters, int $mode): string {
    $input = grapheme_str_split($string);
    $set = [];
    foreach ($characters as $c) {
        $set[Normalizer::normalize($c, Normalizer::FORM_C)] = true;
    }

    if ($mode & 1) {
        $start = 0;
        $len = count($input);
        while ($start < $len && isset($set[Normalizer::normalize($input[$start], Normalizer::FORM_C)])) {
            $start++;
        }
        $input = array_slice($input, $start);
    }
    if ($mode & 2) {
        while ($input !== [] && isset($set[Normalizer::normalize(array_last($input), Normalizer::FORM_C)])) {
            array_pop($input);
        }
    }

    return implode('', $input);
}

$inputs = [
    "",
    "a",
    "abc",
    "  hello  ",
    "abc\r\n",
    "\r\nabc\r\n",
    "\r\n\n\r",
    "a\u{0308}h\u{00E4}",
    "e\u{0301}abc\u{00E9}",
    "e\u{0302}\u{0323}mid\u{1EC7}",
    "e\u{0323}\u{0302}mid\u{00EA}\u{0323}",
    "\u{1100}\u{1161}\u{11A8}mid\u{AC01}",
    "\u{2126}mid\u{03A9}",
    "\u{2000}mid\u{2002}",
    " \u{0301}abc \u{0301}",
    "\u{1F44D}\u{1F3FD}mid\u{1F44D}\u{1F3FD}",
    "\u{1F468}\u{200D}\u{1F469}\u{200D}\u{1F467}x",
    "\u{1F1FB}\u{1F1F3}\u{1F1FB}",
    "\u{1F1FB}\u{1F1F3}\u{1F1FB}\u{1F1F3}",
    "\u{2764}\u{FE0F}x\u{2764}",
    "\0a\0b\0",
    "日本語テスト日本語",
];

$charSets = [
    [],
    [" "],
    ["a"],
    ["a", "b", "c"],
    ["\n"],
    ["\r"],
    ["\r\n"],
    ["\r", "\n"],
    ["\r", "\n", "\r\n"],
    ["a\u{0308}"],
    ["\u{00E4}"],
    ["e"],
    ["\u{0301}"],
    ["e\u{0301}"],
    ["\u{00E9}"],
    ["e\u{0302}\u{0323}"],
    ["e\u{0323}\u{0302}"],
    ["\u{1EC7}"],
    ["\u{1100}\u{1161}\u{11A8}"],
    ["\u{AC01}"],
    ["\u{03A9}"],
    ["\u{2002}"],
    [" \u{0301}"],
    ["\u{1F44D}"],
    ["\u{1F44D}\u{1F3FD}"],
    ["\u{1F468}\u{200D}\u{1F469}\u{200D}\u{1F467}"],
    ["\u{1F1FB}"],
    ["\u{1F1F3}"],
    ["\u{1F1FB}\u{1F1F3}"],
    ["\u{2764}"],
    ["\u{2764}\u{FE0F}"],
    ["\0"],
    ["a", "\0"],
    ["日", "本", "語"],
];

$checked = 0;
$mismatches = 0;

foreach ($inputs as $str) {
    foreach ($charSets as $chars) {
        foreach ([['grapheme_trim', 3], ['grapheme_ltrim', 1], ['grapheme_rtrim', 2]] as [$fn, $mode]) {
            $actual = $fn($str, $chars);
            $expected = reference_grapheme_trim($str, $chars, $mode);
            $checked++;
            if ($actual !== $expected) {
                $mismatches++;
                $charsHex = implode(',', array_map('bin2hex', $chars));
                echo "MISMATCH $fn(" . bin2hex($str) . ", [$charsHex]): got "
                    . var_export($actual, true) . " expected " . bin2hex($expected) . "\n";
            }
        }
    }
}

echo "checked=$checked mismatches=$mismatches\n";

?>
--EXPECT--
checked=2244 mismatches=0
