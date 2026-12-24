--TEST--
Tracing JIT: exit group allocated while a trace is emitted must not be overwritten
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.jit=tracing
opcache.jit_buffer_size=64M
opcache.jit_hot_loop=64
opcache.jit_hot_func=127
opcache.jit_hot_return=8
opcache.jit_hot_side_exit=8
--FILE--
<?php
function add(array &$m, array $row): void
{
    $m[0] += $row['a'];
    $m[1] += $row['b'];
    $m[2] += $row['c'];
    $m[3] += $row['d'];
    $m[4] += $row['e'];
    $m[5] += $row['f'];
}

$row = ['a' => 1.5, 'b' => 1.5, 'c' => 1.5, 'd' => 1.5, 'e' => 1.5, 'f' => 1.5];
$m = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];

// Compile traces for float += float. Exit points duplicated during emission
// need a second exit group.
for ($i = 0; $i < 1000; $i++) {
    add($m, $row);
}

// Take the side exits with int += float.
for ($i = 0; $i < 600; $i++) {
    $m[$i % 6] = 7;
    add($m, $row);
}

echo implode(', ', $m), "\n";
?>
--EXPECT--
16, 14.5, 13, 11.5, 10, 8.5
