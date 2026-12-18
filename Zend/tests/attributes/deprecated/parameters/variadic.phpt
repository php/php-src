--TEST--
Deprecated cannot target a variadic parameter
--FILE--
<?php
function f(#[Deprecated] ...$values) {}
?>
--EXPECTF--
Fatal error: Cannot apply #[\Deprecated] to a required or variadic parameter in %s on line %d
