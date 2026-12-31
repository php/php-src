--TEST--
GH-15869 014: Two Fibers suspended in a release, the first one to start finishes first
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

    public function __construct(public bool $suspend) {}

    public function __destruct() {
        self::$destructed++;
        if ($this->suspend) {
            Fiber::suspend();
        }
    }
}

function release(bool $suspend) {
    $head = null;
    for ($i = 0; $i < 100000; $i++) {
        $node = new Node($suspend && $i === 0);
        $node->next = $head;
        $head = $node;
    }
    unset($node);
    $head = null;
}

// The draining state belongs to the native stack of the Fiber. The loops of
// $a and $b end in the order they were started, not in the reverse order.
$a = new Fiber(release(...));
$b = new Fiber(release(...));
$a->start(true);
$b->start(true);
$a->resume();
$b->resume();
var_dump(Node::$destructed);
unset($a, $b);

// Nothing is left behind by the two Fibers: new Fibers release everything.
// Two of them, alive at the same time, reuse the VM stacks of both $a and $b.
Node::$destructed = 0;
$c = new Fiber(release(...));
$d = new Fiber(release(...));
$c->start(true);
$d->start(true);
$c->resume();
$d->resume();
var_dump(Node::$destructed);
unset($c, $d);

// And so does the main context.
Node::$destructed = 0;
release(false);
var_dump(Node::$destructed);

?>
--EXPECT--
int(200000)
int(200000)
int(100000)
