--TEST--
Pipe operator with aliased assert() when zend.assertions=-1
--INI--
zend.assertions=-1
--FILE--
<?php

use function assert as a;

var_dump(range(0, 10) |> a(...));
var_dump(range(0, 10) |> '\assert'(...));

?>
--EXPECT--
bool(true)
bool(true)
