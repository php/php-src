--TEST--
GH-24430 (SEGV in zend_generator_dtor_storage when GC closes cyclic generators in a Fiber)
--CREDITS--
calysteon
--FILE--
<?php
$chunks = [];
for ($i = 0; $i < 32; $i++) {
    $chunks[] = str_repeat('A', 4000);
}
unset($chunks);

function gen() {
    try {
        yield;
    } finally {
    }
}

class D {
    public $self;
    public $gen;

    public function __destruct() {
        throw new Exception('from destructor');
    }
}

(new Fiber(function () {
    $d = new D();
    $d->self = $d;
    $d->gen = gen();
    $d->gen->current();
    unset($d);
    try {
        gc_collect_cycles();
    } catch (Exception $e) {
        echo $e::class, ': ', $e->getMessage(), PHP_EOL;
    }
}))->start();

echo "Done", PHP_EOL;
?>
--EXPECT--
Exception: from destructor
Done
