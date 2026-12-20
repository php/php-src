--TEST--
iterable\ functions behave like their userland implementations
--FILE--
<?php

require __DIR__ . '/userland.inc';

class Log implements Iterator {
    public static array $calls = [];
    public function __construct(private array $entries, private string $failIn = '', private int $failAt = 0, private int $i = 0) {}
    private function call(string $method): void {
        self::$calls[] = $method;
        if ($method === $this->failIn && $this->i === $this->failAt) {
            throw new LogicException("$method failed");
        }
    }
    public function rewind(): void { $this->call('rewind'); $this->i = 0; }
    public function valid(): bool { $this->call('valid'); return $this->i < count($this->entries); }
    public function current(): mixed { $this->call('current'); return $this->entries[$this->i][1]; }
    public function key(): mixed { $this->call('key'); return $this->entries[$this->i][0]; }
    public function next(): void { $this->call('next'); $this->i++; }
}

class Aggregate implements IteratorAggregate {
    public function __construct(private array $array) {}
    public function getIterator(): Iterator { Log::$calls[] = 'getIterator'; return new ArrayIterator($this->array); }
}

function gen(array $entries): Generator {
    foreach ($entries as [$key, $value]) {
        yield $key => $value;
    }
}

const ENTRIES = [['a', 1], ['b', 2], ['a', 3], [7, 4], ['c', 5]];

/* Every source is created twice: once for each implementation. */
$sources = [
    'empty array' => fn() => [],
    'list' => fn() => [1, 2, 3, 4, 5],
    'array with keys' => fn() => ['a' => 1, 5 => 2, 'c' => 3],
    'generator' => fn() => gen(ENTRIES),
    'empty generator' => fn() => gen([]),
    'Iterator' => fn() => new Log(ENTRIES),
    'ArrayIterator' => fn() => new ArrayIterator(['x' => 1, 'y' => 2, 'z' => 3]),
    'IteratorAggregate' => fn() => new Aggregate(['x' => 1, 'y' => 2, 'z' => 3]),
];

/* Entries as pairs, because keys can repeat and need not be scalars. */
function entries(iterable $iterable): array {
    $entries = [];
    foreach ($iterable as $key => $value) {
        $entries[] = [$key, $value];
    }
    return $entries;
}

function callback(string $name, callable $callback): Closure {
    return function (...$args) use ($name, $callback) {
        Log::$calls[] = $name . json_encode($args);
        return $callback(...$args);
    };
}

$scenarios = [
    'map' => fn($ns, $src) => entries("$ns\\map"($src, callback('cb', fn($v, $k) => [$k, $v]))),
    'filter' => fn($ns, $src) => entries("$ns\\filter"($src, callback('cb', fn($v, $k) => $v % 2))),
    'filter by key' => fn($ns, $src) => entries("$ns\\filter"($src, callback('cb', fn($v, $k) => is_string($k)))),
    'take 0' => fn($ns, $src) => entries("$ns\\take"($src, 0)),
    'take 2' => fn($ns, $src) => entries("$ns\\take"($src, 2)),
    'take 99' => fn($ns, $src) => entries("$ns\\take"($src, 99)),
    'take -1' => fn($ns, $src) => "$ns\\take"($src, -1),
    'skip 0' => fn($ns, $src) => entries("$ns\\skip"($src, 0)),
    'skip -1' => fn($ns, $src) => "$ns\\skip"($src, -1),
    'chunk 1' => fn($ns, $src) => entries("$ns\\chunk"($src, 1)),
    'chunk 2' => fn($ns, $src) => entries("$ns\\chunk"($src, 2)),
    'chunk 99' => fn($ns, $src) => entries("$ns\\chunk"($src, 99)),
    'chunk 0' => fn($ns, $src) => "$ns\\chunk"($src, 0),
    'concat' => fn($ns, $src) => entries("$ns\\concat"([9], $src, ['a' => 8])),
    'concat one' => fn($ns, $src) => entries("$ns\\concat"($src)),
    'zip' => fn($ns, $src) => entries("$ns\\zip"($src, [10, 20, 30])),
    'zip, shorter first' => fn($ns, $src) => entries("$ns\\zip"([10, 20], $src)),
    'zip one' => fn($ns, $src) => entries("$ns\\zip"($src)),
    'reduce' => fn($ns, $src) => "$ns\\reduce"($src, callback('cb', fn($c, $v, $k) => "$c|$k=$v"), 'init'),
    'reduce without initial' => fn($ns, $src) => "$ns\\reduce"($src, callback('cb', fn($c, $v) => (int) $c + $v)),
    'any' => fn($ns, $src) => "$ns\\any"($src, callback('cb', fn($v) => $v === 2)),
    'any, no match' => fn($ns, $src) => "$ns\\any"($src, callback('cb', fn($v) => false)),
    'all' => fn($ns, $src) => "$ns\\all"($src, callback('cb', fn($v) => $v < 3)),
    'all, all match' => fn($ns, $src) => "$ns\\all"($src, callback('cb', fn($v) => true)),
    'first' => fn($ns, $src) => "$ns\\first"($src),
    'collect' => fn($ns, $src) => "$ns\\collect"($src),
    'collect with keys' => fn($ns, $src) => "$ns\\collect"($src, true),
    'chain' => fn($ns, $src) => "$ns\\collect"("$ns\\take"("$ns\\map"("$ns\\filter"($src,
        callback('filter', fn($v) => $v > 1)), callback('map', fn($v) => $v * 10)), 2)),
    'early break' => function ($ns, $src) {
        foreach ("$ns\\map"($src, callback('cb', fn($v) => $v)) as $value) {
            return $value;
        }
    },
    'callback throws' => fn($ns, $src) => entries("$ns\\map"($src, callback('cb', fn($v) => $v === 2 ? throw new DomainException('cb') : $v))),
    'partially consumed result' => function ($ns, $src) {
        $result = "$ns\\map"($src, fn($v) => $v);
        foreach ($result as $value) {
            break;
        }
        return [entries($result), entries($result)];
    },
];

/* The native functions do not fetch what they do not use: skipped values and
 * keys, the value for first_key() and anything for count(). */
$resultOnly = [
    'skip 2' => fn($ns, $src) => entries("$ns\\skip"($src, 2)),
    'skip 99' => fn($ns, $src) => entries("$ns\\skip"($src, 99)),
    'first_key' => fn($ns, $src) => "$ns\\first_key"($src),
    'count' => fn($ns, $src) => "$ns\\count"($src),
];

function run(string $ns, callable $scenario, mixed $source): string {
    Log::$calls = [];
    try {
        $result = json_encode($scenario($ns, $source));
    } catch (ValueError $e) {
        /* The native message has the function name as a prefix. */
        $result = $e::class . ': ' . preg_replace('/^.*?\(\): /', '', $e->getMessage());
    } catch (Throwable $e) {
        $result = $e::class . ': ' . $e->getMessage();
    }
    return $result . "\n" . implode(' ', Log::$calls);
}

$different = 0;
$compare = function (string $name, string $native, string $userland) use (&$different) {
    if ($native !== $userland) {
        $different++;
        echo "DIFFERENT: $name\n--- native\n$native\n--- userland\n$userland\n";
    }
};

foreach ($sources as $sourceName => $source) {
    foreach ($scenarios as $name => $scenario) {
        $compare("$name, $sourceName", run('iterable', $scenario, $source()), run('userland', $scenario, $source()));
    }
    foreach ($resultOnly as $name => $scenario) {
        $compare("$name, $sourceName",
            strtok(run('iterable', $scenario, $source()), "\n"), strtok(run('userland', $scenario, $source()), "\n"));
    }
}
echo count($sources) * (count($scenarios) + count($resultOnly)), " comparisons with sources\n";

/* An exception in every method of the source, at the first and at the second entry. */
$n = 0;
foreach (['rewind', 'valid', 'current', 'key', 'next'] as $method) {
    foreach ([0, 1] as $at) {
        foreach ($scenarios as $name => $scenario) {
            $source = fn() => new Log(ENTRIES, $method, $at);
            $compare("$name, $method() fails at $at", run('iterable', $scenario, $source()), run('userland', $scenario, $source()));
            $n++;
        }
    }
}
echo $n, " comparisons with failing sources\n";

/* A generator that was already advanced. */
$n = 0;
foreach ($scenarios + $resultOnly as $name => $scenario) {
    $source = function () { $generator = gen(ENTRIES); $generator->next(); return $generator; };
    $compare("$name, advanced generator",
        strtok(run('iterable', $scenario, $source()), "\n"), strtok(run('userland', $scenario, $source()), "\n"));
    $n++;
}
echo $n, " comparisons with an advanced generator\n";

/* Nothing is read before the result is used. */
foreach (['map', 'filter', 'take', 'skip', 'chunk', 'concat', 'zip'] as $function) {
    foreach (['iterable', 'userland'] as $ns) {
        Log::$calls = [];
        $args = match ($function) {
            'map', 'filter' => [fn($v) => $v],
            'take', 'skip', 'chunk' => [1],
            default => [],
        };
        $result = "$ns\\$function"(new Aggregate([1]), ...$args);
        if (Log::$calls !== []) {
            $different++;
            echo "DIFFERENT: $ns\\$function() is not lazy\n";
        }
    }
}

$ranges = [[], [5], [0, 3], [1, 1], [3, 1], [0, 5, 2], [0, 6, 2], [1, 10, 4], [5, 1, -2], [10, 1, -4], [1, 5, -1], [-2, 2],
    [0, PHP_INT_MAX, -1], [0, PHP_INT_MIN, -1], [0, PHP_INT_MIN, 1], [0, 1, 0],
    [PHP_INT_MAX - 1], [PHP_INT_MAX], [PHP_INT_MAX - 5, PHP_INT_MAX, 2], [PHP_INT_MAX - 5, PHP_INT_MAX, 4],
    [PHP_INT_MIN + 1, PHP_INT_MIN, -1], [PHP_INT_MIN + 5, PHP_INT_MIN, -4], [PHP_INT_MAX, PHP_INT_MAX],
    [PHP_INT_MIN, PHP_INT_MAX, PHP_INT_MAX], [PHP_INT_MAX, PHP_INT_MIN, PHP_INT_MIN], [PHP_INT_MIN, PHP_INT_MIN, PHP_INT_MIN],
    [PHP_INT_MIN, PHP_INT_MAX, 1], [PHP_INT_MAX, PHP_INT_MIN, -1], [-1, PHP_INT_MAX, PHP_INT_MAX], [1, PHP_INT_MIN, PHP_INT_MIN]];
foreach ($ranges as $args) {
    $scenario = fn($ns, $args) => var_export("$ns\\collect"("$ns\\take"("$ns\\range"(...$args), 4), true), true);
    $compare('range ' . json_encode($args), run('iterable', $scenario, $args), run('userland', $scenario, $args));
}
echo count($ranges), " comparisons of range()\n";

$keys = [[[1.7, 'float']], [[true, 'bool']], [[null, 'null']], [['5', 'numeric string']], [[new stdClass, 'object']], [[[], 'array']]];
foreach ($keys as $entries) {
    $scenario = fn($ns, $entries) => "$ns\\collect"(gen($entries), true);
    $compare('collect with key ' . json_encode($entries[0][0]), @run('iterable', $scenario, $entries), @run('userland', $scenario, $entries));
}
echo count($keys), " comparisons of collect() with keys\n";

echo $different, " different\n";

?>
--EXPECT--
280 comparisons with sources
310 comparisons with failing sources
35 comparisons with an advanced generator
30 comparisons of range()
6 comparisons of collect() with keys
0 different
