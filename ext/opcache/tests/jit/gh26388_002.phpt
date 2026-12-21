--TEST--
GH-26388 (tracing JIT continues after an exception from a bitwise compound assignment)
--CREDITS--
Jiang Yuancheng
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit_buffer_size=64M
opcache.jit=tracing
--FILE--
<?php
set_error_handler(function ($no, $str) {
    throw new ErrorException($str);
});

$ran = 0;

function bw_assign(int|string $a, float $b) {
    global $ran;
    $a |= $b;
    if ($b == 1.5) {
        $ran++;
    }
    return $a;
}

for ($i = 0; $i < 2000; $i++) {
    try {
        bw_assign($i % 50 == 0 ? 'x' : 1, 2.0);
    } catch (TypeError $e) {
    }
    try {
        bw_assign(1, 1.5);
    } catch (ErrorException $e) {
    }
}
var_dump($ran);
?>
--EXPECT--
int(0)
