--TEST--
GH-15869 003: Destructors of a deep linked list run from head to tail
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
    public static int $expected = 0;
    public static int $outOfOrder = 0;
    public static int $destructed = 0;
    public $next = null;

    public function __construct(public int $id) {}

    public function __destruct() {
        if ($this->id !== self::$expected++) {
            self::$outOfOrder++;
        }
        self::$destructed++;
    }
}

$count = 100000;
$head = null;
for ($i = $count - 1; $i >= 0; $i--) {
    $node = new Node($i);
    $node->next = $head;
    $head = $node;
}
unset($node);

$head = null;

var_dump(Node::$destructed === $count);
var_dump(Node::$outOfOrder);

?>
--EXPECT--
bool(true)
int(0)
