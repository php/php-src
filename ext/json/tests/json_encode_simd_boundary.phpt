--TEST--
json_encode() strings around the 16-byte scan chunk boundary
--FILE--
<?php

$failures = [];
function check($label, $actual, $expected) {
    global $failures;
    if ($actual !== $expected) {
        $failures[] = "$label: expected " . var_export($expected, true) . ", got " . var_export($actual, true);
    }
}

// Clean ASCII around the chunk size.
foreach ([0, 1, 15, 16, 17, 31, 32, 33] as $len) {
    $s = str_repeat('a', $len);
    check("clean len=$len", json_encode($s), '"' . $s . '"');
}

// A single escaped byte at various offsets and string lengths.
foreach ([0, 1, 5, 10, 14, 15, 16, 17] as $off) {
    foreach ([16, 24, 32] as $len) {
        if ($off >= $len) {
            continue;
        }
        $head = str_repeat('a', $off);
        $tail = str_repeat('a', $len - $off - 1);
        check("quote off=$off len=$len", json_encode($head . '"' . $tail), '"' . $head . '\\"' . $tail . '"');
    }
}

// Multi-byte sequences straddling the boundary.
$sequences = [
    '2-byte' => ["\xc3\xa9", '\\u00e9', [14, 15, 16]],
    '3-byte' => ["\xe2\x82\xac", '\\u20ac', [13, 14, 15, 16]],
    '4-byte' => ["\xf0\x9f\x98\x80", '\\ud83d\\ude00', [12, 13, 14, 15, 16]],
];
foreach ($sequences as $name => [$raw, $escaped, $offsets]) {
    foreach ($offsets as $off) {
        $head = str_repeat('a', $off);
        $tail = str_repeat('a', 20 - $off - strlen($raw));
        check("$name off=$off", json_encode($head . $raw . $tail), '"' . $head . $escaped . $tail . '"');
        check("$name off=$off unescaped", json_encode($head . $raw . $tail, JSON_UNESCAPED_UNICODE),
            '"' . $head . $raw . $tail . '"');
    }
}

// Control characters, each preceded by a clean byte so that the vector mask
// (not the scalar check at the start of a chunk) has to find them.
$short = [8 => '\\b', 9 => '\\t', 10 => '\\n', 12 => '\\f', 13 => '\\r'];
$control = '';
$escaped = '';
for ($i = 0; $i < 32; $i++) {
    $control .= 'a' . chr($i);
    $escaped .= 'a' . ($short[$i] ?? sprintf('\\u%04x', $i));
}
check('control', json_encode($control), '"' . $escaped . '"');
check('del', json_encode(str_repeat('a', 16) . "\x7f"), '"' . str_repeat('a', 16) . "\x7f" . '"');

// Invalid UTF-8 after the fast path has already appended bytes.
foreach ([14, 15, 16, 17] as $off) {
    $head = str_repeat('a', $off);
    $tail = str_repeat('a', 19 - $off);
    $s = $head . "\xb0" . $tail;
    check("invalid off=$off", json_encode($s), false);
    check("invalid off=$off ignore", json_encode($s, JSON_INVALID_UTF8_IGNORE), '"' . $head . $tail . '"');
    check("invalid off=$off substitute", json_encode($s, JSON_INVALID_UTF8_SUBSTITUTE),
        '"' . $head . '\\ufffd' . $tail . '"');
    check("invalid off=$off partial", json_encode($s, JSON_PARTIAL_OUTPUT_ON_ERROR), 'null');
    check("invalid off=$off partial in array", json_encode([$s, 1], JSON_PARTIAL_OUTPUT_ON_ERROR), '[null,1]');
}

// Special characters in the middle of a chunk (offsets 1, 15, 17), not only at its start.
$pad = str_repeat('x', 20);
$options = [
    ['\\', 0, '\\\\'],
    ['<', JSON_HEX_TAG, '\\u003C'],
    ['>', JSON_HEX_TAG, '\\u003E'],
    ["'", JSON_HEX_APOS, '\\u0027'],
    ['"', JSON_HEX_QUOT, '\\u0022'],
    ['&', JSON_HEX_AMP, '\\u0026'],
];
foreach ([0, 1, 15, 16, 17] as $off) {
    $lead = str_repeat('x', $off);
    foreach ($options as [$c, $flag, $hex]) {
        $s = $lead . $c . $pad;
        $default = $c === '"' ? '\\"' : ($c === '\\' ? '\\\\' : $c);
        check("$c default off=$off", json_encode($s), '"' . $lead . $default . $pad . '"');
        if ($flag) {
            check("$c hex off=$off", json_encode($s, $flag), '"' . $lead . $hex . $pad . '"');
        }
    }
    $s = $lead . '/' . $pad;
    check("slash off=$off", json_encode($s), '"' . $lead . '\\/' . $pad . '"');
    check("slash unescaped off=$off", json_encode($s, JSON_UNESCAPED_SLASHES), '"' . $lead . '/' . $pad . '"');
}

// Several different escapes in one chunk.
$mixed = "a\"b\\c/d\n\xc3\xa9x\xe2\x82\xacy\xf0\x9f\x98\x80z";
$mixedEscaped = 'a\\"b\\\\c\\/d\\n\\u00e9x\\u20acy\\ud83d\\ude00z';
foreach ([0, 1, 7, 13, 15, 16] as $off) {
    $lead = str_repeat('x', $off);
    check("mixed off=$off", json_encode($lead . $mixed), '"' . $lead . $mixedEscaped . '"');
}

// U+2028 after a full chunk of clean bytes.
$s = $pad . "\xe2\x80\xa8" . $pad;
check('u2028 default', json_encode($s), '"' . $pad . '\\u2028' . $pad . '"');
check('u2028 unescaped unicode', json_encode($s, JSON_UNESCAPED_UNICODE), '"' . $pad . '\\u2028' . $pad . '"');
check('u2028 unescaped line terminators', json_encode($s, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_LINE_TERMINATORS),
    '"' . $s . '"');

echo $failures ? implode("\n", $failures) : 'OK', "\n";
?>
--EXPECT--
OK
