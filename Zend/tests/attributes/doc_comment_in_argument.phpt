--TEST--
Doc comments in attribute arguments do not leak
--FILE--
<?php

/** outer */
#[Attr(/** inner */ 1)]
function f() {}

var_dump((new ReflectionFunction('f'))->getDocComment());

?>
--EXPECT--
string(12) "/** outer */"
