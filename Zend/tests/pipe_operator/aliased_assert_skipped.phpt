--TEST--
Pipe operator with aliased assert() when zend.assertions=0
--INI--
zend.assertions=0
--FILE--
<?php

use function assert as a;

var_dump(range(0, 10) |> a(...));
var_dump(range(0, 10) |> '\assert'(...));

?>
--EXPECT--
bool(true)
bool(true)
