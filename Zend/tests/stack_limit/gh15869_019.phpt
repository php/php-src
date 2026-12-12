--TEST--
GH-15869 019: Three Fibers suspended in a release, finished in a mixed order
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

// The loops end in the order $c, $a, $b: not in the order they were started,
// and not in the reverse order either.
$a = new Fiber(release(...));
$b = new Fiber(release(...));
$c = new Fiber(release(...));
$a->start(true);
$b->start(true);
$c->start(true);
$c->resume();
$a->resume();
$b->resume();
var_dump(Node::$destructed);
unset($a, $b, $c);

Node::$destructed = 0;
$d = new Fiber(release(...));
$e = new Fiber(release(...));
$d->start(true);
$e->start(true);
$d->resume();
$e->resume();
var_dump(Node::$destructed);
unset($d, $e);

Node::$destructed = 0;
release(false);
var_dump(Node::$destructed);

?>
--EXPECT--
int(300000)
int(200000)
int(100000)
