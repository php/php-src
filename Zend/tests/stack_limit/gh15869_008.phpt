--TEST--
GH-15869 008: Garbage cycles collected next to a deep live list, and during its release
--SKIPIF--
<?php
if (ini_get('zend.max_allowed_stack_size') === false) {
    die('skip No stack limit support');
}
?>
--INI--
zend.max_allowed_stack_size=1M
memory_limit=256M
zend.enable_gc=1
--FILE--
<?php

class Node {
    public static int $destructed = 0;
    public static int $collected = 0;
    public $next = null;

    public function __construct(public int $id) {}

    public function __destruct() {
        self::$destructed++;
        if ($this->id === 70000) {
            // The collector runs while the deferred release is in progress
            $a = new Node(-1);
            $a->next = $a;
            $a = null;
            self::$collected += gc_collect_cycles();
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

// Garbage cycles are collected while the deep list is alive
for ($i = 0; $i < 10; $i++) {
    $a = new Node(-1);
    $b = new Node(-1);
    $a->next = $b;
    $b->next = $a;
}
unset($a, $b);
var_dump(gc_collect_cycles());
var_dump(Node::$destructed);

// The list nodes are possible roots while the list is shared
$alias = $head;
$head = null;
var_dump(gc_collect_cycles());
var_dump(Node::$destructed);

// Release the list. The destructor of one node collects a cycle meanwhile
$alias = null;
var_dump(Node::$destructed);
var_dump(Node::$collected);

?>
--EXPECT--
int(20)
int(20)
int(0)
int(20)
int(100021)
int(1)
