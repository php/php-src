--TEST--
htmlspecialchars() resumes escaping after consecutive UTF-8 characters
--FILE--
<?php
$run = "я日😀";
foreach ([0, 1, 15, 16, 17, 31, 32, 33] as $len) {
    $prefix = str_repeat('a', $len) . $run . 'x' . $run;
    foreach ([
        ['', $prefix],
        ['<&"', $prefix . '&lt;&amp;&quot;'],
        ["\xE2\x82", $prefix . "\u{FFFD}"],
        ["\x80&", $prefix . "\u{FFFD}&amp;"],
    ] as [$suffix, $expected]) {
        $actual = htmlspecialchars($prefix . $suffix, ENT_QUOTES | ENT_SUBSTITUTE, 'UTF-8');
        if ($actual !== $expected) {
            var_dump($len, $suffix, $actual);
        }
    }
}
echo "Done\n";
?>
--EXPECT--
Done
