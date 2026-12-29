--TEST--
GH-25169 (Tracing JIT: $i + 1 after ++$i reads the new $i from the old one's spill slot)
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.jit=tracing
opcache.jit_buffer_size=64M
--EXTENSIONS--
opcache
--FILE--
<?php
abstract class A {
    // Counts the pairs $i < $j below count($v), so four elements give 6.
    static function f(array $v): int {
        $x = 0;
        $s = [0, 0, 0, 0, 0, 0, 0, 0];
        for ($i = 0, $max = count($v) - 1; $i <= $max; ++$i) {
            $i2 = $i << 1;
            $t = $v[$i];
            $c = static::C;
            $s[$i2] = $t;
            for ($j = $i + 1; $j <= $max; ++$j) {
                $x++;
                $t = 1;
            }
            $s[$i] = $c;
        }
        return $x;
    }
}
class B extends A { const C = 1; }

for ($k = 0; $k < 5; $k++) {
    B::f([1]);
}
$results = [];
for ($k = 0; $k < 200; $k++) {
    $results[] = B::f([1, 1, 1, 1]);
}
echo json_encode(array_count_values($results)), "\n";
?>
--EXPECT--
{"6":200}
