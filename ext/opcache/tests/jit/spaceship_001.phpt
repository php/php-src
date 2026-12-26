--TEST--
Tracing JIT must store the spaceship result used by switch
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
--EXTENSIONS--
opcache
--FILE--
<?php
function cmp(int $a, int $b): string {
    switch ($a <=> $b) {
        case -1: return "less";
        case 0: return "equal";
        case 1: return "greater";
    }
    return "BAD";
}

$count = [];
for ($i = 0; $i < 1000; $i++) {
    $r = cmp($i % 3, 1);
    $count[$r] = ($count[$r] ?? 0) + 1;
}
print_r($count);
?>
--EXPECT--
Array
(
    [less] => 334
    [equal] => 333
    [greater] => 333
)
