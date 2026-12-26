--TEST--
GH-15869 001: Releasing a deeply nested array does not overflow the stack
--SKIPIF--
<?php
if (ini_get('zend.max_allowed_stack_size') === false) {
    die('skip No stack limit support');
}
?>
--INI--
zend.max_allowed_stack_size=1M
memory_limit=256M
--FILE--
<?php

$before = memory_get_usage();

$a = [];
for ($i = 0; $i < 100000; $i++) {
    $a = [$a];
}
echo "built\n";

$a = null;
echo "released\n";

// Nothing was left behind by the deferred release
var_dump(memory_get_usage() - $before < 1024);

// The same with a reference, a nested array and a string key in each level
$a = [];
for ($i = 0; $i < 100000; $i++) {
    $a = ['x' => [&$a, 1], 'y' => 'z'];
}
echo "built\n";
unset($a);
echo "released\n";

?>
--EXPECT--
built
released
bool(true)
built
released
