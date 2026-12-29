--TEST--
htmlspecialchars() resumes escaping after consecutive UTF-8 characters
--FILE--
<?php
$run = "я日😀";
$half = str_repeat($run, 2);
foreach ([0, 1, 15, 16, 17, 31, 32, 33] as $len) {
    $padding = str_repeat('a', $len);
    $prefix = $padding . $run . 'x' . $run;
    foreach ([
        [$prefix, $prefix],
        [$prefix . '<&"', $prefix . '&lt;&amp;&quot;'],
        [$prefix . "\xE2\x82", $prefix . "\u{FFFD}"],
        [$prefix . "\x80&", $prefix . "\u{FFFD}&amp;"],
        [$padding . $half . $half, $padding . $half . $half],
        [$padding . $half . "\x80" . $half . '<', $padding . $half . "\u{FFFD}" . $half . '&lt;'],
    ] as [$input, $expected]) {
        $actual = htmlspecialchars($input, ENT_QUOTES | ENT_SUBSTITUTE, 'UTF-8');
        if ($actual !== $expected) {
            var_dump($len, $input, $actual);
        }
    }
}
echo "Done\n";
?>
--EXPECT--
Done
