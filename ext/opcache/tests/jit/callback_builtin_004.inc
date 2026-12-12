<?php

function gt0($x) {
    return $x > 0;
}

function not0($x) {
    return !$x;
}

function asbool($x) {
    return (bool) $x;
}

function inc1($x) {
    return $x + 1;
}

function id($x) {
    return $x;
}

function cmp($a, $b) {
    return $a <=> $b;
}

class Tick {
    public static $n = 0;
    public $hold;
    public function __destruct() {
        self::$n++;
    }
}

function run() {
    $packed = [1, 0, -2, 4];
    var_dump(array_map('gt0', $packed));
    var_dump(array_map(fn($x) => $x > 0, $packed));
    var_dump(array_map('not0', $packed));
    var_dump(array_map('asbool', $packed));

    $holes = [1, 0, 2];
    unset($holes[1]);
    var_dump(array_map('gt0', $holes));

    $hash = ["a" => 1, "b" => 0, "c" => -3];
    var_dump(array_map('gt0', $hash));
    var_dump(array_filter([1, 0, 2, 0, 3], 'gt0'));
    var_dump(array_filter([], 'gt0'));

    $wide = array_map('inc1', [PHP_INT_MAX, 1]);
    var_dump(is_float($wide[0]), $wide[1]);

    $sorted = [3, 1, 2];
    usort($sorted, 'cmp');
    var_dump($sorted);
}

function cycle() {
    $o = new Tick;
    $src = [$o];
    $out = array_map('id', $src);
    $o->hold = $out;
    return $out;
}

for ($i = 0; $i < 3; $i++) {
    run();
}
for ($i = 0; $i < 3; $i++) {
    $c = cycle();
    unset($c);
    gc_collect_cycles();
}
$jit = opcache_get_status()['jit'];
var_dump(Tick::$n);
var_dump($jit['buffer_free'] < $jit['buffer_size']);
