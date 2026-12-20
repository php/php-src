--TEST--
Tracing JIT: FETCH_DIM_R exception during operand destruction must not free a stale result
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_buffer_size=64M
--FILE--
<?php
class D {
    public function __construct(public int $n) {}

    public function __destruct() {
        if ($this->n % 100 == 99) {
            throw new Exception("d$this->n");
        }
    }
}

function mk(int $i): array {
    return [$i, new D($i)];
}

function run(): array {
    $log = [];
    for ($i = 0; $i < 300; $i++) {
        try {
            $x = mk($i)[0];
            $log[] = "v" . $x;
        } catch (Exception $e) {
            $log[] = "C" . $i;
        }
    }
    return $log;
}

$log = run();
echo implode(",", array_slice($log, 196, 6)), "\n";
echo implode(",", array_slice($log, 296, 4)), "\n";
?>
--EXPECT--
v196,v197,v198,C199,v200,v201
v296,v297,v298,C299
