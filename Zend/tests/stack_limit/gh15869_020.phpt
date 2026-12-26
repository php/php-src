--TEST--
GH-15869 020: Fatal error in a deferred destructor inside a Fiber, while another Fiber is suspended in a release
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
    public $next = null;

    public function __construct(public int $id, public bool $suspend) {}

    public function __destruct() {
        if ($this->id === 99999) {
            if ($this->suspend) {
                Fiber::suspend();
            } else {
                // A fatal error unwinds with a bailout, which abandons the release of the list
                @trigger_error('Fatal error in the destructor of the tail', E_USER_ERROR);
            }
        }
    }
}

function build(bool $suspend) {
    $head = null;
    for ($i = 99999; $i >= 0; $i--) {
        $node = new Node($i, $suspend);
        $node->next = $head;
        $head = $node;
    }
    return $head;
}

register_shutdown_function(function () {
    // Releasing deep structures must still work
    $before = memory_get_usage();
    $a = [];
    for ($i = 0; $i < 100000; $i++) {
        $a = [$a];
    }
    $a = null;
    var_dump(memory_get_usage() - $before < 1024);
});

$suspended = new Fiber(function () {
    $head = build(true);
    $head = null;
});
$suspended->start();

$fatal = new Fiber(function () {
    $head = build(false);
    $head = null;
});
$fatal->start();
echo "not reached\n";

?>
--EXPECTF--
Fatal error: Fatal error in the destructor of the tail in %s on line %d
bool(true)
