--TEST--
GH-26528 (SEGV in Generator::throw() with two generators delegating to the same generator)
--FILE--
<?php

function from() {
    yield 1;
}

function caught($from) {
    try {
        yield from $from;
    } catch (Exception $e) {
        echo "Caught ", $e::class, ": ", $e->getMessage(), "\n";
    }
}

function uncaught($from) {
    yield from $from;
}

function yieldAgain($from) {
    try {
        yield from $from;
    } catch (ClosedGeneratorException $e) {
        try {
            yield 2;
        } catch (Exception $e) {
            echo "Caught at second yield: ", $e->getMessage(), "\n";
        }
        yield 3;
    }
}

foreach (['caught', 'uncaught', 'yieldAgain'] as $name) {
    echo "-- $name --\n";
    $from = from();
    $a = caught($from);
    $b = $name($from);
    $a->current();
    $b->current();
    $a->throw(new Exception("first"));
    try {
        var_dump($b->throw(new Exception("second")));
    } catch (Exception $e) {
        echo "Outside ", $e::class, ": ", $e->getMessage(), "\n";
        if ($e->getPrevious()) {
            echo "Previous ", $e->getPrevious()::class, ": ", $e->getPrevious()->getMessage(), "\n";
        }
    }
    var_dump($b->valid());
}

?>
--EXPECT--
-- caught --
Caught Exception: first
Caught ClosedGeneratorException: Generator yielded from aborted, no return value available
Outside Exception: second
bool(false)
-- uncaught --
Caught Exception: first
Outside Exception: second
Previous ClosedGeneratorException: Generator yielded from aborted, no return value available
bool(false)
-- yieldAgain --
Caught Exception: first
Caught at second yield: second
int(3)
bool(true)
