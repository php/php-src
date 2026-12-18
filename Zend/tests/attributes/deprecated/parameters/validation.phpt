--TEST--
DelayedTargetValidation defers invalid parameter deprecations to reflection
--FILE--
<?php
function f(#[DelayedTargetValidation, Deprecated] $required) {}
f(1);
try {
    (new ReflectionParameter('f', 0))->getAttributes(Deprecated::class)[0]->newInstance();
} catch (Error $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
Cannot apply #[\Deprecated] to a required or variadic parameter
