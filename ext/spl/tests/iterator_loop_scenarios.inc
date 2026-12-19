<?php
// Helpers for iterator_loop_equivalence.phpt.
// Shared helpers (global namespace).
class Log {
    public static array $lines = [];
    public static function add(string $s): void { self::$lines[] = $s; }
    public static function flush(): string { $s = implode(' ', self::$lines); self::$lines = []; return $s; }
}
class LoggingIterator implements Iterator {
    private int $i = 0;
    public function __construct(private array $data, private ?int $throwAt = null) {}
    public function rewind(): void { Log::add('rewind'); $this->i = 0; }
    public function valid(): bool { Log::add('valid'); return $this->i < count($this->data); }
    public function current(): mixed { Log::add('current'); if ($this->i === $this->throwAt) throw new Exception('current'); return array_values($this->data)[$this->i]; }
    public function key(): mixed { Log::add('key'); return array_keys($this->data)[$this->i]; }
    public function next(): void { Log::add('next'); $this->i++; }
}
class Agg implements IteratorAggregate {
    public function getIterator(): Iterator { Log::add('getIterator'); return new ArrayIterator(['x' => 1, 'y' => 2, 'z' => 3]); }
}
class Dtor {
    public function __construct(public int $v, public bool $throw = false) {}
    public function __destruct() { Log::add("dtor{$this->v}"); if ($this->throw) { $this->throw = false; throw new Exception("dtor{$this->v}"); } }
}
class Typed {
    public int $v = 0;
    public int $k = 0;
}
function gen3() { yield 'a' => 1; yield 'b' => 2; yield 'c' => 3; }
function run(string $label, callable $f): void {
    try {
        $r = $f();
        $out = var_export($r, true);
    } catch (Throwable $e) {
        $out = get_class($e) . ': ' . $e->getMessage();
    }
    $log = Log::flush();
    echo str_pad($label, 28), str_replace("\n", ' ', $out), $log !== '' ? "  [$log]" : '', "\n";
}
