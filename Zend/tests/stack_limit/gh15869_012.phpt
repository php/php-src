--TEST--
GH-15869 012: A deep structure released by a destructor that runs in a deferred release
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

class Inner {
    public static int $destructed = 0;
    public $next = null;

    public function __destruct() {
        self::$destructed++;
    }
}

class Outer {
    public static int $destructed = 0;
    public $next = null;

    public function __construct(public int $id) {}

    public function __destruct() {
        self::$destructed++;
        if ($this->id === 99999) {
            // The destructor of the tail runs in the loop releasing the list,
            // and releases a structure that is as deep.
            $head = null;
            for ($i = 0; $i < 100000; $i++) {
                $node = new Inner();
                $node->next = $head;
                $head = $node;
            }
            unset($node);
            $head = null;
            echo "Inner destructed in the destructor: ", Inner::$destructed, "\n";
        }
    }
}

$head = null;
for ($i = 99999; $i >= 0; $i--) {
    $node = new Outer($i);
    $node->next = $head;
    $head = $node;
}
unset($node);

$head = null;
echo "Outer destructed: ", Outer::$destructed, "\n";

?>
--EXPECT--
Inner destructed in the destructor: 100000
Outer destructed: 100000
