--TEST--
GH-15869 013: A Fiber suspended by a destructor in a deferred release
--SKIPIF--
<?php
if (ini_get('zend.max_allowed_stack_size') === false) {
    die('skip No stack limit support');
}
?>
--INI--
zend.max_allowed_stack_size=1M
fiber.stack_size=1M
memory_limit=256M
--FILE--
<?php

class Node {
    public static int $destructed = 0;
    public $next = null;

    public function __construct(public int $id) {}

    public function __destruct() {
        self::$destructed++;
        if ($this->id === 99999) {
            Fiber::suspend('suspended in the destructor of the tail');
        }
    }
}

$fiber = new Fiber(function () {
    $head = null;
    for ($i = 99999; $i >= 0; $i--) {
        $node = new Node($i);
        $node->next = $head;
        $head = $node;
    }
    unset($node);
    $head = null;
    return 'released';
});

echo $fiber->start(), "\n";

// The release in the Fiber is suspended in the middle. Another one runs meanwhile.
$before = memory_get_usage();
$a = [];
for ($i = 0; $i < 100000; $i++) {
    $a = [$a];
}
$a = null;
var_dump(memory_get_usage() - $before < 1024);

$fiber->resume();
echo $fiber->getReturn(), "\n";
var_dump(Node::$destructed);

// And again, once the Fiber is done
$a = [];
for ($i = 0; $i < 100000; $i++) {
    $a = [$a];
}
$a = null;
echo "done\n";

?>
--EXPECT--
suspended in the destructor of the tail
bool(true)
released
int(100000)
done
