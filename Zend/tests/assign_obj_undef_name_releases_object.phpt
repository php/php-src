--TEST--
Releasing the object while the property name is being read must not leak or crash
--FILE--
<?php
set_error_handler(function () { $GLOBALS['a'] = null; });

$a = new stdClass;
$a->{$u} = str_repeat("v", 9);
var_dump($a);

$a = new stdClass;
var_dump($a->{$u} = str_repeat("r", 3));

class N {
    function __toString(): string { $GLOBALS['a'] = null; return "p"; }
}
$a = new stdClass;
$a->{new N} = str_repeat("v", 9);
var_dump($a);

set_error_handler(function ($n, $m) { $GLOBALS['a'] = null; throw new Exception($m); });
$a = new stdClass;
try {
    $a->{$u} = [1];
} catch (Exception $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
NULL
string(3) "rrr"
NULL
Undefined variable $u
