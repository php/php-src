<?php

/* Userland implementations of the iterable\ functions, as given in the RFC. */

namespace userland;

function map(iterable $iterable, callable $callback): iterable {
    foreach ($iterable as $key => $value) {
        yield $key => $callback($value, $key);
    }
}

function filter(iterable $iterable, callable $callback): iterable {
    foreach ($iterable as $key => $value) {
        if ($callback($value, $key)) {
            yield $key => $value;
        }
    }
}

function take(iterable $iterable, int $length): iterable {
    if ($length < 0) {
        throw new \ValueError('Argument #2 ($length) must be greater than or equal to 0');
    }
    return (function () use ($iterable, $length) {
        if ($length === 0) {
            return;
        }
        foreach ($iterable as $key => $value) {
            yield $key => $value;
            if (--$length === 0) {
                return;
            }
        }
    })();
}

function skip(iterable $iterable, int $offset): iterable {
    if ($offset < 0) {
        throw new \ValueError('Argument #2 ($offset) must be greater than or equal to 0');
    }
    return (function () use ($iterable, $offset) {
        foreach ($iterable as $key => $value) {
            if ($offset > 0) {
                $offset--;
                continue;
            }
            yield $key => $value;
        }
    })();
}

function chunk(iterable $iterable, int $size): iterable {
    if ($size < 1) {
        throw new \ValueError('Argument #2 ($size) must be greater than 0');
    }
    return (function () use ($iterable, $size) {
        $chunk = [];
        foreach ($iterable as $value) {
            $chunk[] = $value;
            if (\count($chunk) === $size) {
                yield $chunk;
                $chunk = [];
            }
        }
        if ($chunk !== []) {
            yield $chunk;
        }
    })();
}

function concat(iterable ...$iterables): iterable {
    foreach ($iterables as $iterable) {
        foreach ($iterable as $key => $value) {
            yield $key => $value;
        }
    }
}

function zip(iterable ...$iterables): iterable {
    if ($iterables === []) {
        return;
    }
    $iterators = [];
    for ($first = true; ; $first = false) {
        $values = [];
        foreach ($iterables as $i => $iterable) {
            if ($first) {
                $iterators[$i] = iterator($iterable);
                $iterators[$i]->rewind();
            } else {
                $iterators[$i]->next();
            }
            if (!$iterators[$i]->valid()) {
                return;
            }
            $values[] = $iterators[$i]->current();
        }
        yield $values;
    }
}

/* Helper of zip(), not part of the proposal. */
function iterator(iterable $iterable): \Iterator {
    if (\is_array($iterable)) {
        return new \ArrayIterator($iterable);
    }
    while ($iterable instanceof \IteratorAggregate) {
        $iterable = $iterable->getIterator();
    }
    return $iterable instanceof \Iterator ? $iterable : new \IteratorIterator($iterable);
}

function range(int $start = 0, int $end = PHP_INT_MAX, int $step = 1): iterable {
    if ($step === 0) {
        throw new \ValueError('Argument #3 ($step) cannot be 0');
    }
    return (function () use ($start, $end, $step) {
        for ($i = $start; $step > 0 ? $i <= $end : $i >= $end; $i += $step) {
            yield $i;
            /* Stop before $i + $step would pass $end or overflow. */
            if ($step > 0 ? $end - $i < $step : $end - $i > $step) {
                return;
            }
        }
    })();
}

function reduce(iterable $iterable, callable $callback, mixed $initial = null): mixed {
    $carry = $initial;
    foreach ($iterable as $key => $value) {
        $carry = $callback($carry, $value, $key);
    }
    return $carry;
}

function any(iterable $iterable, callable $callback): bool {
    foreach ($iterable as $key => $value) {
        if ($callback($value, $key)) {
            return true;
        }
    }
    return false;
}

function all(iterable $iterable, callable $callback): bool {
    foreach ($iterable as $key => $value) {
        if (!$callback($value, $key)) {
            return false;
        }
    }
    return true;
}

function first(iterable $iterable): mixed {
    foreach ($iterable as $value) {
        return $value;
    }
    return null;
}

function first_key(iterable $iterable): mixed {
    foreach ($iterable as $key => $value) {
        return $key;
    }
    return null;
}

function count(iterable $iterable): int {
    $count = 0;
    foreach ($iterable as $value) {
        $count++;
    }
    return $count;
}

function collect(iterable $iterable, bool $preserve_keys = false): array {
    $array = [];
    if ($preserve_keys) {
        foreach ($iterable as $key => $value) {
            $array[$key] = $value;
        }
    } else {
        foreach ($iterable as $value) {
            $array[] = $value;
        }
    }
    return $array;
}
