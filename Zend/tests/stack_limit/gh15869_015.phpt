--TEST--
GH-15869 015: Two Fibers started by a destructor in the middle of a release, resumed in reverse order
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
    public static array $fibers = [];
    public static bool $started = false;
    public $next = null;

    public function __construct(public int $id, public bool $inFiber) {}

    public function __destruct() {
        self::$destructed++;
        if (!$this->inFiber && $this->id === 50000 && !self::$started) {
            // Started from the middle of a release of the main context.
            self::$started = true;
            for ($i = 0; $i < 2; $i++) {
                self::$fibers[$i] = new Fiber(static function () {
                    $head = chain(true);
                    $head = null;
                });
                self::$fibers[$i]->start();
            }
        } elseif ($this->inFiber && $this->id === 99999) {
            Fiber::suspend();
        }
    }
}

function chain(bool $inFiber) {
    $head = null;
    for ($i = 99999; $i >= 0; $i--) {
        $node = new Node($i, $inFiber);
        $node->next = $head;
        $head = $node;
    }
    return $head;
}

$head = chain(false);
$head = null;
echo "main release done: ", Node::$destructed, "\n";

// The Fiber started last is the first to finish, then the other one.
Node::$fibers[1]->resume();
Node::$fibers[0]->resume();
var_dump(Node::$destructed);

// Neither of them leaves its state behind for the main context.
Node::$destructed = 0;
$head = chain(false);
$head = null;
var_dump(Node::$destructed);

?>
--EXPECT--
main release done: 300000
int(300000)
int(100000)
