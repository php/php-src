--TEST--
GH-15869 004: Exceptions thrown by destructors of a deep list propagate and the rest is released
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

    public function __construct(public int $id) {}

    public function __destruct() {
        self::$destructed++;
        if ($this->id === 50000 || $this->id === 99999) {
            throw new Exception("Node $this->id");
        }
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

try {
    $head = null;
    echo "not reached\n";
} catch (Exception $e) {
    // The second exception is chained to the first
    echo get_class($e), ': ', $e->getMessage(), "\n";
    echo get_class($e->getPrevious()), ': ', $e->getPrevious()->getMessage(), "\n";
    var_dump($e->getPrevious()->getPrevious());
}

// Every destructor ran, despite the exceptions
var_dump(Node::$destructed === $count);

?>
--EXPECT--
Exception: Node 99999
Exception: Node 50000
NULL
bool(true)
