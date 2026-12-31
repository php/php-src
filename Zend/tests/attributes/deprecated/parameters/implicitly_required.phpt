--TEST--
Deprecated cannot target a parameter made required by a later parameter
--FILE--
<?php
function f(#[Deprecated] $old = 1, $required) {}
?>
--EXPECTF--
Deprecated: f(): Optional parameter $old declared before required parameter $required is implicitly treated as a required parameter in %s on line %d

Fatal error: Cannot apply #[\Deprecated] to a required or variadic parameter in %s on line %d
