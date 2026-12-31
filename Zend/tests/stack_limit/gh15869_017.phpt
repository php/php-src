--TEST--
GH-15869 017: A Fiber suspended in a release and never resumed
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
        if ($this->id === 50000) {
            Fiber::suspend('suspended in the middle of the release');
        }
        if (self::$destructed === 100000) {
            echo "all destructors ran\n";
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
    echo "not reached\n";
});

echo $fiber->start(), "\n";

// The Fiber is not resumed. Its release goes on when it is destroyed at the end
// of the script, and the memory leak detector of debug builds has nothing to say.
echo "end of script\n";

?>
--EXPECT--
suspended in the middle of the release
end of script
all destructors ran
