--TEST--
Stack overflow in array_flatten() with deeply nested arrays
--SKIPIF--
<?php
if (ini_get('zend.max_allowed_stack_size') === false) {
    die('skip No stack limit support');
}
if (getenv('SKIP_ASAN')) {
    die('skip ASAN needs different stack limit setting due to more stack space usage');
}
?>
--INI--
zend.max_allowed_stack_size=256K
--FILE--
<?php
/* Each level has two elements. After the stack limit Error, the function must
 * not visit the second element, so there is only one Error. */
$a = [];
for ($i = 0; $i < 30000; $i++) {
    $a = [$a, []];
}

try {
    array_flatten($a);
} catch (Throwable $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
    var_dump($e->getPrevious());
}

/* A small depth stays below the stack limit. This call also shows that the
 * failed call removed all recursion flags. */
var_dump(count(array_flatten($a, 10)));
?>
--EXPECTF--
Error: Maximum call stack size of %d bytes (zend.max_allowed_stack_size - zend.reserved_stack_size) reached. Infinite recursion?
NULL
int(2)
