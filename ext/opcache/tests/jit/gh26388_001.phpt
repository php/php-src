--TEST--
GH-26388 (function JIT continues after an exception from a diagnostic or a set hook)
--CREDITS--
Jiang Yuancheng
--EXTENSIONS--
opcache
--FILE--
<?php
set_error_handler(function ($no, $str) {
    throw new ErrorException($str);
});

final class E {
    public $h { set { throw new Exception('hook'); } }
}

$ran = [];

function cast_string(float $a) { global $ran; $r = (string) $a; $ran[] = __FUNCTION__; return $r; }
function cast_array(float $a) { global $ran; $r = (array) $a; $ran[] = __FUNCTION__; return $r; }
function cast_object(float $a) { global $ran; $r = (object) $a; $ran[] = __FUNCTION__; return $r; }
function concat(float $a) { global $ran; $r = $a . 'x'; $ran[] = __FUNCTION__; return $r; }
function concat_assign(string $s, float $a) { global $ran; $s .= $a; $ran[] = __FUNCTION__; return $s; }
function rope(float $a) { global $ran; $r = "a{$a}b"; $ran[] = __FUNCTION__; return $r; }
function set_hook() { global $ran; $o = new E; $o->h = 1; $ran[] = __FUNCTION__; return $o; }
function power(int $a, int $b) { global $ran; $r = $a ** $b; $ran[] = __FUNCTION__; return $r; }
function power_assign(int $a, int $b) { global $ran; $a **= $b; $ran[] = __FUNCTION__; return $a; }
function bool_xor(float $a) { global $ran; $r = ($a xor true); $ran[] = __FUNCTION__; return $r; }
function bw_assign(int $a, float $b) { global $ran; $a |= $b; $ran[] = __FUNCTION__; return $a; }

$calls = [
    ['cast_string', NAN],
    ['cast_array', NAN],
    ['cast_object', NAN],
    ['concat', NAN],
    ['concat_assign', 'x', NAN],
    ['rope', NAN],
    ['set_hook'],
    ['power', 0, -1],
    ['power_assign', 0, -1],
    ['bool_xor', NAN],
    ['bw_assign', 1, 1.5],
];

foreach ($calls as $call) {
    $f = array_shift($call);
    try {
        $f(...$call);
    } catch (Exception $e) {
        echo $f, ': ', $e::class, ': ', $e->getMessage(), PHP_EOL;
    }
}
var_dump($ran);
?>
--EXPECT--
cast_string: ErrorException: unexpected NAN value was coerced to string
cast_array: ErrorException: unexpected NAN value was coerced to array
cast_object: ErrorException: unexpected NAN value was coerced to object
concat: ErrorException: unexpected NAN value was coerced to string
concat_assign: ErrorException: unexpected NAN value was coerced to string
rope: ErrorException: unexpected NAN value was coerced to string
set_hook: Exception: hook
power: ErrorException: Power of base 0 and negative exponent is deprecated
power_assign: ErrorException: Power of base 0 and negative exponent is deprecated
bool_xor: ErrorException: unexpected NAN value was coerced to bool
bw_assign: ErrorException: Implicit conversion from float 1.5 to int loses precision
array(0) {
}
