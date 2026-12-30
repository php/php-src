--TEST--
Releasing an ArrayObject from the error handler during a write fetch must not leak
--EXTENSIONS--
spl
--FILE--
<?php
set_error_handler(function () { $GLOBALS['a'] = null; });

$a = new ArrayObject([]);
$a[$u][] = new stdClass;
var_dump($a);

$a = new ArrayObject([]);
$r = &$a[null];
var_dump($a, $r);

$a = new ArrayObject([]);
$a[null][0] = str_repeat("v", 9);
var_dump($a);

$a = new ArrayObject([]);
$a["k"][0] .= str_repeat("v", 3);
var_dump($a);
?>
--EXPECT--
NULL
NULL
NULL
NULL
NULL
