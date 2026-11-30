--TEST--
GH-25855: PFA must not reuse a cached signature compiled for another function whose closure reuses the same address
--FILE--
<?php
function pfa($c) { return $c(?, 2); }

$c = Closure::fromCallable('str_repeat');
$p = pfa($c);
unset($p, $c);

// The closure wrapping round() may be allocated at the same address as the
// freed closure wrapping str_repeat(); the runtime cache must not treat the
// pointer as a stable identity.
$c = Closure::fromCallable('round');
$p = pfa($c);
echo new ReflectionFunction($p)->getParameters()[0], "\n";
var_dump($p(1.2345));

// Same for fake closures obtained from first-class callable syntax
function f($x) { return $x * 3; }
$o = new ArrayObject([1, 2, 3]);
unset($o);
$g = array_sum(...);
$p2 = $g(?);
unset($g, $p2);
echo "Done\n";
?>
--EXPECT--
Parameter #0 [ <required> int|float $num ]
float(1.23)
Done
