--TEST--
GH-15869 018: A Fiber started by a destructor in the middle of a release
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
    public static ?Fiber $fiber = null;
    public static bool $started = false;
    public $next = null;

    public function __construct(public int $id, public bool $inFiber) {}

    public function __destruct() {
        self::$destructed++;
        if (!$this->inFiber && $this->id === 50000 && !self::$started) {
            // Started from the middle of a release of the main context.
            self::$started = true;
            self::$fiber = new Fiber(static function () {
                $head = chain(true);
                $head = null;
                return 'released in the Fiber';
            });
            self::$fiber->start();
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

// The release in the Fiber ends while the main context is not releasing anything.
Node::$fiber->resume();
echo Node::$fiber->getReturn(), "\n";
var_dump(Node::$destructed);

// The state of the main context was not taken over by the Fiber.
Node::$destructed = 0;
$head = chain(false);
$head = null;
var_dump(Node::$destructed);

?>
--EXPECT--
main release done: 200000
released in the Fiber
int(200000)
int(100000)
