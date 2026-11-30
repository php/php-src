--TEST--
GH-15869 007: Releasing two independent deep branches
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
    public static array $destructed = ['a' => 0, 'b' => 0];
    public $next = null;

    public function __construct(public string $branch) {}

    public function __destruct() {
        self::$destructed[$this->branch]++;
    }
}

function chain(string $branch, int $length) {
    $head = null;
    for ($i = 0; $i < $length; $i++) {
        $node = new Node($branch);
        $node->next = $head;
        $head = $node;
    }
    return $head;
}

// Two branches of different depth, one of them behind an array
$root = ['first' => chain('a', 80000), 'second' => [chain('b', 60000)]];

$root = null;
var_dump(Node::$destructed);

// Both branches reachable from one object
$root = new Node('a');
$root->next = [chain('a', 70000), chain('b', 70000)];
$root = null;
var_dump(Node::$destructed);

?>
--EXPECT--
array(2) {
  ["a"]=>
  int(80000)
  ["b"]=>
  int(60000)
}
array(2) {
  ["a"]=>
  int(150001)
  ["b"]=>
  int(130000)
}
