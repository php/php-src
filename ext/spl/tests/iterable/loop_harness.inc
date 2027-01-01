<?php

function out(mixed ...$values): void {
    Log::$calls[] = 'out' . json_encode($values);
}

function cb(string $name, mixed ...$args): mixed {
    Log::$calls[] = $name . json_encode($args);
    return $args[$name === 'r' ? 1 : 0] ?? null;
}

function twice($v) {
    return cb('twice', ...func_get_args()) * 2;
}

class Tracked {
    public function __construct(public $id) {}
    public function __destruct() { Log::$calls[] = "destruct {$this->id}"; }
}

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
    public function __destruct() { self::$calls[] = 'source destroyed'; }
}

class Aggregate implements IteratorAggregate {
    public function __construct(private array $array) {}
    public function getIterator(): Iterator { Log::$calls[] = 'getIterator'; return new ArrayIterator($this->array); }
}

function gen(array $entries): Generator {
    try {
        foreach ($entries as [$key, $value]) {
            yield $key => $value;
        }
    } finally {
        Log::$calls[] = 'generator finished';
    }
}

const ENTRIES = [['a', 1], ['b', 2], ['a', 3], [7, 4]];

function sources(): array {
    $sources = [
        'empty array' => fn() => [],
        'list' => fn() => [1, 2, 3, 4],
        'array with keys' => fn() => ['a' => 1, 5 => 2, 'c' => 3],
        'generator' => fn() => gen(ENTRIES),
        'advanced generator' => function () { $g = gen(ENTRIES); $g->next(); return $g; },
        'Iterator' => fn() => new Log(ENTRIES),
        'IteratorAggregate' => fn() => new Aggregate(['x' => 1, 'y' => 2, 'z' => 3]),
        'int' => fn() => 5,
        'null' => fn() => null,
        'object' => fn() => new stdClass,
    ];
    foreach (['rewind', 'valid', 'current', 'key', 'next'] as $method) {
        foreach ([0, 1] as $at) {
            $sources["$method() fails at $at"] = fn() => new Log(ENTRIES, $method, $at);
        }
    }
    return $sources;
}

function run(callable $case, mixed $source): string {
    Log::$calls = [];
    /* The name of a closure has its line, which differs between the two forms. */
    set_error_handler(function (int $type, string $message) {
        Log::$calls[] = 'error[' . preg_replace('/^.*\\(\\): /', '', $message) . ']';
        return true;
    });
    try {
        $result = json_encode($case($source));
    } catch (Throwable $e) {
        $result = $e::class . ': ' . $e->getMessage();
    }
    unset($source);
    return $result . "\n" . implode(' ', Log::$calls);
}

function compare(array $cases): void {
    $different = 0;
    $n = 0;
    foreach (sources() as $sourceName => $source) {
        foreach ($cases as $name => $case) {
            $loop = run($case['loop'], $source());
            $call = run($case['call'], $source());
            $n++;
            if ($loop !== $call) {
                $different++;
                echo "DIFFERENT: $name, $sourceName\n--- loop\n$loop\n--- call\n$call\n";
            }
        }
    }
    echo "$n comparisons, $different different\n";
}
