--TEST--
Deeply nested native generators hit the call stack limit instead of crashing
--EXTENSIONS--
zend_test
--SKIPIF--
<?php
if (ini_get("zend.max_allowed_stack_size") === false) {
    die("skip No stack limit support");
}
if (getenv("SKIP_ASAN")) {
    die("skip ASAN needs different stack limit setting due to more stack space usage");
}
?>
--INI--
zend.max_allowed_stack_size=512K
memory_limit=-1
--FILE--
<?php

$gen = [1];
for ($i = 0; $i < 10000; $i++) {
    $gen = zend_test_native_generator_map($gen, fn ($v) => $v);
}

try {
    foreach ($gen as $v) {}
} catch (Error $e) {
    echo $e->getMessage(), "\n";
}

?>
--EXPECTF--
Maximum call stack size of %d bytes (zend.max_allowed_stack_size - zend.reserved_stack_size) reached. Infinite recursion?
