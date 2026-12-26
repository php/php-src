--TEST--
A native generator behaves like the equivalent userland generator
--EXTENSIONS--
zend_test
--FILE--
<?php

function userland_map(iterable $iterable, callable $callback): Generator {
    foreach ($iterable as $key => $value) {
        yield $key => $callback($value, $key);
    }
}

function source(array &$log, int $n = 3): Generator {
    $log[] = 'source start';
    try {
        for ($i = 1; $i <= $n; $i++) {
            $log[] = "source yield $i";
            yield "k$i" => $i;
        }
    } finally {
        $log[] = 'source finally';
    }
    $log[] = 'source end';
    return 'source return';
}

function describe(Throwable $e): string {
    return get_class($e) . ': ' . $e->getMessage();
}

$scenarios = [];

$scenarios['foreach over array'] = function (callable $map) {
    $log = [];
    foreach ($map(['a' => 1, 5 => 2, 3], fn ($v, $k) => "$k=$v") as $k => $v) {
        $log[] = [$k, $v];
    }
    return $log;
};

$scenarios['laziness'] = function (callable $map) {
    $log = [];
    $gen = $map(source($log), function ($v, $k) use (&$log) { $log[] = "cb $k"; return $v * 10; });
    $log[] = 'created';
    $log[] = $gen->current();
    $log[] = 'after current';
    $log[] = $gen->key();
    $gen->next();
    $log[] = $gen->current();
    return $log;
};

$scenarios['manual iteration to the end'] = function (callable $map) {
    $log = [];
    $gen = $map(source($log, 2), fn ($v) => $v * 10);
    while ($gen->valid()) {
        $log[] = [$gen->key(), $gen->current()];
        $gen->next();
    }
    $log[] = [$gen->valid(), $gen->key(), $gen->current(), $gen->getReturn()];
    $gen->next();
    $log[] = $gen->valid();
    return $log;
};

$scenarios['rewind'] = function (callable $map) {
    $log = [];
    $gen = $map([1, 2, 3], fn ($v) => $v * 10);
    $gen->rewind();
    $log[] = $gen->current();
    $gen->rewind();
    $gen->next();
    try {
        $gen->rewind();
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    $log[] = $gen->current();
    return $log;
};

$scenarios['send'] = function (callable $map) {
    $log = [];
    $gen = $map([1, 2, 3], fn ($v) => $v * 10);
    $log[] = $gen->send('ignored');
    $log[] = $gen->send('ignored');
    $log[] = $gen->send('ignored');
    $log[] = $gen->valid();
    $log[] = $gen->send('ignored');
    return $log;
};

$scenarios['throw'] = function (callable $map) {
    $log = [];
    $gen = $map(source($log), fn ($v) => $v * 10);
    $log[] = $gen->current();
    try {
        $gen->throw(new RuntimeException('thrown in'));
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    $log[] = $gen->valid();
    $log[] = $gen->current();
    try {
        $gen->getReturn();
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    try {
        $gen->throw(new RuntimeException('thrown in again'));
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    return $log;
};

$scenarios['throw before start'] = function (callable $map) {
    $log = [];
    $gen = $map(source($log), fn ($v) => $v * 10);
    try {
        $gen->throw(new RuntimeException('thrown in'));
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    $log[] = $gen->valid();
    return $log;
};

$scenarios['getReturn too early'] = function (callable $map) {
    $log = [];
    $gen = $map([1], fn ($v) => $v);
    try {
        $gen->getReturn();
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    return $log;
};

$scenarios['callback throws'] = function (callable $map) {
    $log = [];
    $gen = $map(source($log), function ($v) {
        if ($v === 2) {
            throw new LogicException('from callback');
        }
        return $v;
    });
    try {
        foreach ($gen as $k => $v) {
            $log[] = [$k, $v];
        }
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    $log[] = $gen->valid();
    try {
        foreach ($gen as $v) {}
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    return $log;
};

$scenarios['source throws'] = function (callable $map) {
    $log = [];
    $src = (function () { yield 1; throw new LogicException('from source'); })();
    try {
        foreach ($map($src, fn ($v) => $v) as $v) {
            $log[] = $v;
        }
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    return $log;
};

$scenarios['yield from'] = function (callable $map) {
    $log = [];
    $outer = (function () use ($map, &$log) {
        yield 'before' => 0;
        $ret = yield from $map(source($log, 2), fn ($v) => $v * 10);
        $log[] = ['yield from result', $ret];
        yield 'after' => 99;
    })();
    foreach ($outer as $k => $v) {
        $log[] = [$k, $v];
    }
    return $log;
};

$scenarios['yield from, throw into delegate'] = function (callable $map) {
    $log = [];
    $outer = (function () use ($map, &$log) {
        try {
            yield from $map(source($log), fn ($v) => $v * 10);
        } catch (Throwable $e) {
            $log[] = 'outer caught ' . describe($e);
        }
        yield 'recovered';
    })();
    $log[] = $outer->current();
    $log[] = $outer->throw(new RuntimeException('thrown in'));
    return $log;
};

$scenarios['yield from, delegate callback throws'] = function (callable $map) {
    $log = [];
    $outer = (function () use ($map, &$log) {
        try {
            yield from $map([1, 2], function ($v) {
                if ($v === 2) {
                    throw new LogicException('from callback');
                }
                return $v;
            });
        } catch (Throwable $e) {
            $log[] = 'outer caught ' . describe($e);
        }
        yield 'recovered';
    })();
    foreach ($outer as $v) {
        $log[] = $v;
    }
    return $log;
};

$scenarios['yield from shared by two generators'] = function (callable $map) {
    $log = [];
    $inner = $map([1, 2, 3, 4], fn ($v) => $v * 10);
    $a = (function () use ($inner) { return yield from $inner; })();
    $b = (function () use ($inner) { return yield from $inner; })();
    $log[] = $a->current();
    $log[] = $b->current();
    $a->next();
    $log[] = $b->current();
    $b->next();
    $log[] = $a->current();
    $a->next();
    $b->next();
    $log[] = [$a->valid(), $b->valid(), $a->getReturn(), $b->getReturn()];
    return $log;
};

$scenarios['re-entrant resume'] = function (callable $map) {
    $log = [];
    $gen = $map([1, 2], function ($v) use (&$gen, &$log) {
        try {
            $gen->next();
        } catch (Throwable $e) {
            $log[] = describe($e);
        }
        return $v;
    });
    foreach ($gen as $v) {
        $log[] = $v;
    }
    return $log;
};

$scenarios['early destruction'] = function (callable $map) {
    $log = [];
    $gen = $map(source($log), fn ($v) => $v * 10);
    foreach ($gen as $v) {
        $log[] = $v;
        break;
    }
    $log[] = 'before unset';
    unset($gen);
    $log[] = 'after unset';
    return $log;
};

$scenarios['never started'] = function (callable $map) {
    $log = [];
    $gen = $map(source($log), fn ($v) => $v * 10);
    unset($gen);
    $log[] = 'after unset';
    return $log;
};

$scenarios['by-reference foreach'] = function (callable $map) {
    $log = [];
    try {
        foreach ($map([1], fn ($v) => $v) as &$v) {}
    } catch (Throwable $e) {
        $log[] = describe($e);
    }
    return $log;
};

$scenarios['garbage collection of a cycle'] = function (callable $map) {
    $log = [];
    $marker = new stdClass;
    $weak = WeakReference::create($marker);
    $holder = new stdClass;
    $holder->gen = $map(source($log), function ($v) use ($holder, $marker) { return $v; });
    $holder->gen->current();
    unset($holder, $marker);
    $log[] = $weak->get() !== null;
    gc_collect_cycles();
    $log[] = $weak->get() !== null;
    return $log;
};

$scenarios['fiber suspended in callback'] = function (callable $map) {
    $log = [];
    $fiber = new Fiber(function () use ($map, &$log) {
        foreach ($map([1, 2], fn ($v) => Fiber::suspend($v) + $v) as $v) {
            $log[] = $v;
        }
    });
    $log[] = $fiber->start();
    gc_collect_cycles();
    $log[] = $fiber->resume(100);
    $log[] = $fiber->resume(200);
    $log[] = $fiber->isTerminated();
    return $log;
};

$scenarios['fiber destroyed while suspended in callback'] = function (callable $map) {
    $log = [];
    $fiber = new Fiber(function () use ($map, &$log) {
        try {
            foreach ($map(source($log), fn ($v) => Fiber::suspend($v)) as $v) {}
        } finally {
            $log[] = 'fiber finally';
        }
    });
    $log[] = $fiber->start();
    unset($fiber);
    gc_collect_cycles();
    $log[] = 'after unset';
    return $log;
};

$scenarios['iterator_to_array and spread'] = function (callable $map) {
    return [
        iterator_to_array($map(['a' => 1, 'b' => 2], fn ($v) => $v * 10)),
        [...$map([1, 2], fn ($v) => $v * 10)],
        iterator_count($map([1, 2, 3], fn ($v) => $v)),
    ];
};

$scenarios['nested'] = function (callable $map) {
    return iterator_to_array($map($map($map([1, 2, 3], fn ($v) => $v + 1), fn ($v) => $v * 2), fn ($v, $k) => "$k:$v"));
};

$scenarios['instanceof and class'] = function (callable $map) {
    $gen = $map([], fn ($v) => $v);
    return [$gen instanceof Generator, $gen instanceof Iterator, get_class($gen), $gen->valid(), $gen->getReturn()];
};

$impls = [
    'native' => zend_test_native_generator_map(...),
    'userland' => userland_map(...),
];

foreach ($scenarios as $name => $scenario) {
    $results = [];
    foreach ($impls as $impl => $map) {
        try {
            $results[$impl] = $scenario($map);
        } catch (Throwable $e) {
            $results[$impl] = 'UNCAUGHT ' . describe($e);
        }
    }
    if ($results['native'] === $results['userland']) {
        echo "$name: same\n";
    } else {
        echo "$name: DIFFERENT\n";
        echo "native:   ", json_encode($results['native']), "\n";
        echo "userland: ", json_encode($results['userland']), "\n";
    }
}
?>
--EXPECT--
foreach over array: same
laziness: same
manual iteration to the end: same
rewind: same
send: same
throw: same
throw before start: same
getReturn too early: same
callback throws: same
source throws: same
yield from: same
yield from, throw into delegate: same
yield from, delegate callback throws: same
yield from shared by two generators: same
re-entrant resume: same
early destruction: same
never started: same
by-reference foreach: same
garbage collection of a cycle: same
fiber suspended in callback: same
fiber destroyed while suspended in callback: same
iterator_to_array and spread: same
nested: same
instanceof and class: same
