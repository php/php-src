--TEST--
GH-15869 006: Releasing deeply nested arrays and objects mixed together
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
    public static int $destructed = 0;
    public $next = null;
    public $items = [];

    public function __destruct() {
        self::$destructed++;
    }
}

$count = 100000;
$objects = 0;
$x = null;
for ($i = 0; $i < $count; $i++) {
    switch ($i % 4) {
        case 0:
            $x = [$x];
            break;
        case 1:
            $node = new Node();
            $node->next = $x;
            $x = $node;
            $objects++;
            break;
        case 2:
            $node = new Node();
            $node->items = ['a' => $x, 'b' => 1];
            $x = $node;
            $objects++;
            break;
        case 3:
            $x = ['k' => [$x, 'v']];
            break;
    }
}
unset($node);

$x = null;
var_dump(Node::$destructed === $objects, $objects);

?>
--EXPECT--
bool(true)
int(50000)
