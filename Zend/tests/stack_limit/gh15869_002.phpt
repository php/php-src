--TEST--
GH-15869 002: Releasing a deep linked list of objects does not overflow the stack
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

class Node {
    public $next = null;
}

$before = memory_get_usage();

$head = null;
for ($i = 0; $i < 100000; $i++) {
    $node = new Node();
    $node->next = $head;
    $head = $node;
}
unset($node);
echo "built\n";

$head = null;
echo "released\n";

// Nothing was left behind by the deferred release, except the object store buckets
var_dump(memory_get_usage() - $before < 2 * 1024 * 1024);

?>
--EXPECT--
built
released
bool(true)
