--TEST--
pack() accepts GMP values for integer and floating-point format codes
--EXTENSIONS--
gmp
--FILE--
<?php
$n = gmp_init(42);
var_dump(pack('Cfd', $n, $n, $n) === pack('Cfd', 42, 42.0, 42.0));
?>
--EXPECT--
bool(true)
