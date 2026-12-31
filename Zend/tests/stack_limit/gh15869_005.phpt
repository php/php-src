--TEST--
GH-15869 005: An object resurrected by its destructor while its release is deferred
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
    public static int $resurrect = -1;
    public static $saved = null;
    public $next = null;

    public function __construct(public int $id) {}

    public function __destruct() {
        self::$destructed++;
        if ($this->id === self::$resurrect) {
            self::$saved = $this;
        }
    }
}

function build(int $count) {
    $head = null;
    for ($i = $count - 1; $i >= 0; $i--) {
        $node = new Node($i);
        $node->next = $head;
        $head = $node;
    }
    return $head;
}

$count = 100000;

echo "Resurrect the tail\n";
Node::$resurrect = $count - 1;
$head = build($count);
$head = null;
var_dump(Node::$destructed);
var_dump(Node::$saved->id, Node::$saved->next);
Node::$saved = null;
// The destructor is not called a second time
var_dump(Node::$destructed);

echo "Resurrect a node in the middle, together with the rest of the list\n";
Node::$destructed = 0;
Node::$resurrect = 60000;
$head = build($count);
$head = null;
var_dump(Node::$destructed);
$length = 0;
for ($n = Node::$saved; $n !== null; $n = $n->next) {
    $length++;
}
unset($n);
var_dump($length);
Node::$saved = null;
var_dump(Node::$destructed);

?>
--EXPECT--
Resurrect the tail
int(100000)
int(99999)
NULL
int(100000)
Resurrect a node in the middle, together with the rest of the list
int(60001)
int(40000)
int(100000)
