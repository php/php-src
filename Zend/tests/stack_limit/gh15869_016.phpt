--TEST--
GH-15869 016: A Fiber suspended in the middle of a release while the main context releases a deep structure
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

class Leaf {
    public static int $destructed = 0;
    public static ?int $suspendAt = null;

    public function __construct(public int $id) {}

    public function __destruct() {
        self::$destructed++;
        if ($this->id === self::$suspendAt) {
            self::$suspendAt = null;
            Fiber::suspend('suspended in the middle of the release');
        }
    }
}

function build(int $depth) {
    $a = [];
    for ($i = 0; $i < $depth; $i++) {
        $a = [$a, new Leaf($i)];
    }
    return $a;
}

// The leaf is destroyed right after the array below it was queued, so the
// Fiber is suspended with part of the structure still in the queue.
$fiber = new Fiber(function () {
    Leaf::$suspendAt = 50000;
    $a = build(100000);
    $a = null;
    return 'released';
});

echo $fiber->start(), "\n";

// Another release in the main context, while the first one is suspended.
$b = build(100000);
$b = null;
var_dump(Leaf::$destructed >= 100000);

echo $fiber->resume() ?? $fiber->getReturn(), "\n";
var_dump(Leaf::$destructed);

// The Fiber is done, and so is everything it had queued.
$c = build(100000);
$c = null;
var_dump(Leaf::$destructed);

?>
--EXPECT--
suspended in the middle of the release
bool(true)
released
int(200000)
int(300000)
