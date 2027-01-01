--TEST--
Native generator: exceptions thrown into the generator
--EXTENSIONS--
zend_test
--FILE--
<?php

function user_context(callable $exit): Generator {
    try {
        yield 'ctx';
    } catch (Throwable $e) {
        $result = $exit($e);
        if ($result === true) {
            return 'suppressed';
        }
        if (is_int($result)) {
            yield $result;
            return 'continued';
        }
        throw $e;
    }
    $exit(null);
    return 'done';
}

/* The desugaring of using() from the Context Managers v2 RFC. */
function using(Generator $generator, callable $body) {
    $generator->rewind();
    if (!$generator->valid()) {
        throw new Error('Context Manager must yield once, but it returned without yielding');
    }
    $var = $generator->current();
    $result = null;
    try {
        $body($var);
    } catch (Throwable $e) {
        $generator->throw($e);
        if ($generator->valid()) {
            throw new Error('Context Manager did not return');
        }
    } finally {
        unset($var);
        $generator->next();
        if ($generator->valid()) {
            throw new Error('Context Manager did not return');
        }
        try {
            $result = $generator->getReturn();
        } catch (Throwable) {}
    }
    return $result;
}

function scenario(string $name, callable $scenario) {
    $output = [];
    foreach (['zend_test_native_generator_context', 'user_context'] as $context) {
        ob_start();
        try {
            $scenario($context);
        } catch (Throwable $e) {
            echo $e::class, ': ', $e->getMessage(), "\n";
        }
        $output[] = ob_get_clean();
    }
    if ($output[0] === $output[1]) {
        echo $name, ": same\n";
    } else {
        echo $name, ": DIFFERENT\n--- native\n", $output[0], "--- userland\n", $output[1];
    }
}

function report(?Throwable $e) {
    echo 'exit: ', $e ? $e::class . ' ' . $e->getMessage() : 'null', "\n";
}

$throw = function () { throw new RuntimeException('from body'); };

scenario('using, success', function ($context) {
    var_dump(using($context(report(...)), function ($var) { var_dump($var); }));
});

scenario('using, exception is rethrown', function ($context) use ($throw) {
    var_dump(using($context(report(...)), $throw));
});

scenario('using, exception is suppressed', function ($context) use ($throw) {
    var_dump(using($context(function ($e) { report($e); return true; }), $throw));
});

scenario('using, exit throws', function ($context) use ($throw) {
    try {
        using($context(function ($e) { throw new LogicException('from exit', 0, $e); }), $throw);
    } catch (LogicException $e) {
        echo $e->getMessage(), ', previous: ', $e->getPrevious()->getMessage(), "\n";
    }
});

scenario('using, exit throws on success', function ($context) {
    using($context(function ($e) { throw new LogicException('from exit'); }), function () {});
});

scenario('using, manager yields again', function ($context) use ($throw) {
    using($context(fn ($e) => 42), $throw);
});

scenario('throw() returns the next value', function ($context) {
    $generator = $context(fn ($e) => 42);
    var_dump($generator->current());
    var_dump($generator->throw(new Exception('first')));
    var_dump($generator->key(), $generator->valid());
    $generator->next();
    var_dump($generator->valid(), $generator->getReturn());
});

scenario('second throw() is not handled', function ($context) {
    $generator = $context(fn ($e) => 42);
    $generator->current();
    $generator->throw(new Exception('first'));
    try {
        $generator->throw(new Exception('second'));
    } catch (Exception $e) {
        echo $e->getMessage(), "\n";
    }
    var_dump($generator->valid());
    try {
        $generator->getReturn();
    } catch (Exception $e) {
        echo $e->getMessage(), "\n";
    }
});

scenario('throw() before the first element', function ($context) {
    $generator = $context(function ($e) { report($e); return true; });
    var_dump($generator->throw(new Exception('early')));
    var_dump($generator->valid(), $generator->getReturn());
});

scenario('throw() into a finished generator', function ($context) {
    $generator = $context(report(...));
    foreach ($generator as $value);
    try {
        $generator->throw(new Exception('late'));
    } catch (Exception $e) {
        echo $e->getMessage(), "\n";
    }
});

scenario('rethrown exception is the same object', function ($context) {
    $generator = $context(fn ($e) => null);
    $generator->current();
    $exception = new Exception('same');
    try {
        $generator->throw($exception);
    } catch (Exception $e) {
        var_dump($e === $exception, $e->getPrevious());
    }
});

scenario('yield from, exception is suppressed', function ($context) {
    $outer = (function () use ($context) {
        $result = yield from $context(function ($e) { report($e); return true; });
        var_dump($result);
        yield 'after';
    })();
    var_dump($outer->current());
    var_dump($outer->throw(new Exception('into delegate')));
});

scenario('yield from, exception is rethrown', function ($context) {
    $outer = (function () use ($context) {
        try {
            yield from $context(report(...));
        } catch (Exception $e) {
            echo 'outer caught: ', $e->getMessage(), "\n";
            yield 'recovered';
        }
    })();
    $outer->current();
    var_dump($outer->throw(new Exception('into delegate')));
});

scenario('yield from, manager yields again', function ($context) {
    $outer = (function () use ($context) {
        var_dump(yield from $context(fn ($e) => 42));
    })();
    $outer->current();
    var_dump($outer->throw(new Exception('into delegate')));
    $outer->next();
    var_dump($outer->valid());
});

scenario('exit captures the generator', function ($context) {
    $generator = $context(function ($e) use (&$generator) { return true; });
    $weak = WeakReference::create($generator);
    $generator->current();
    unset($generator);
    gc_collect_cycles();
    var_dump($weak->get() === null);
});

scenario('fiber suspended in exit', function ($context) use ($throw) {
    $fiber = new Fiber(function () use ($context, $throw) {
        return using($context(function ($e) { Fiber::suspend('suspended'); return true; }), $throw);
    });
    var_dump($fiber->start());
    $fiber->resume();
    var_dump($fiber->getReturn());
});

scenario('re-entrant throw() from exit', function ($context) {
    $generator = $context(function ($e) use (&$generator) {
        try {
            $generator->throw(new Exception('nested'));
        } catch (Error $error) {
            echo $error->getMessage(), "\n";
        }
        return true;
    });
    $generator->current();
    $generator->throw(new Exception('outer'));
    var_dump($generator->getReturn());
});

?>
--EXPECT--
using, success: same
using, exception is rethrown: same
using, exception is suppressed: same
using, exit throws: same
using, exit throws on success: same
using, manager yields again: same
throw() returns the next value: same
second throw() is not handled: same
throw() before the first element: same
throw() into a finished generator: same
rethrown exception is the same object: same
yield from, exception is suppressed: same
yield from, exception is rethrown: same
yield from, manager yields again: same
exit captures the generator: same
fiber suspended in exit: same
re-entrant throw() from exit: same
