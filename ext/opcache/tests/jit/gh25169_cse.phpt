--TEST--
GH-25169 (JIT: $end - 1 reused by $end-- overwrites $end's spill slot too early)
--CREDITS--
hohphu8
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.jit=tracing
opcache.jit_buffer_size=64M
--EXTENSIONS--
opcache
--FILE--
<?php
function f(int $a, int $b, int $c, int $end): int {
    $a &= 0xff;
    $b &= 0xff;
    $c &= 0xff;
    $sum = 0;
    while ($end > 0) {
        $s = str_repeat('a', $end - 1);
        $a = ($a + 1) & 0xff;
        $b = ($b + 2) & 0xff;
        $c = ($c + 3) & 0xff;
        $s2 = str_repeat('b', ($a + $b + $c) & 3);
        $sum = ($sum + $a + $b + $c + strlen($s) + strlen($s2)) & 0xffff;
        $s3 = str_repeat('c', ($a + $b + $c) & 3);
        $sum = ($sum + $a + $b + $c + strlen($s3) + $end) & 0xffff;
        $end--;
    }
    return $sum;
}

$results = [];
for ($i = 0; $i < 100; $i++) {
    $results[] = f(1, 2, 3, 5);
}
echo json_encode(array_count_values($results)), "\n";
?>
--EXPECT--
{"273":100}
