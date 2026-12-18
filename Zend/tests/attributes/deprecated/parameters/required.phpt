--TEST--
Deprecated cannot target a required parameter
--FILE--
<?php
function f(#[Deprecated] string $required) {}
?>
--EXPECTF--
Fatal error: Cannot apply #[\Deprecated] to a required or variadic parameter in %s on line %d
