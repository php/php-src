--TEST--
GH-15869 009: Releasing a deep structure inside a Fiber
--SKIPIF--
<?php
if (ini_get('zend.max_allowed_stack_size') === false) {
    die('skip No stack limit support');
}
?>
--INI--
fiber.stack_size=1M
memory_limit=256M
--FILE--
<?php

class Node {
    public static int $destructed = 0;
    public $next = null;

    public function __destruct() {
        self::$destructed++;
    }
}

$fiber = new Fiber(function () {
    $head = null;
    for ($i = 0; $i < 100000; $i++) {
        $node = new Node();
        $node->next = $head;
        $head = $node;
    }
    unset($node);
    Fiber::suspend('built');

    $head = null;
    Fiber::suspend('objects released');

    $a = [];
    for ($i = 0; $i < 100000; $i++) {
        $a = [$a];
    }
    $a = null;
    return 'arrays released';
});

echo $fiber->start(), "\n";
echo $fiber->resume(), "\n";
$fiber->resume();
echo $fiber->getReturn(), "\n";
var_dump(Node::$destructed);

?>
--EXPECT--
built
objects released
arrays released
int(100000)
