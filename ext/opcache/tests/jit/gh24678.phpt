--TEST--
GH-24678 (tracing JIT restores a live CV when a side trace ends at a call)
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_buffer_size=64M
opcache.jit_max_polymorphic_calls=0
opcache.jit_hot_side_exit=8
opcache.jit_hot_func=127
opcache.jit_hot_loop=61
opcache.jit_hot_return=8
--SKIPIF--
<?php
if (ini_get('opcache.jit') === false) die('skip PHP is compiled without JIT');
?>
--FILE--
<?php
if (!opcache_get_status(false)['jit']['on']) {
    die("JIT inactive\n");
}

final class Fast { public function get(int $x): int { return 1; } }
final class Slow { public function get(int $x): int { return 0; } }

final class Router
{
    public function __construct(private Fast $fast = new Fast(), private Slow $slow = new Slow()) {}

    public function route(int $addr): int
    {
        $p = $addr & 0x1FFFFFFF;
        if ($p < 0x00800000) {
            return $this->fast->get($p & 0x1FFFFF);
        }
        return $this->slow->get($p - 0x1F801070) + $p;
    }
}

$r = new Router();
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
$r->route(0x801FFA70);
echo $r->route(0x1F801070), "\n";
echo $r->route(0x1F801070), "\n";
echo $r->route(0x1F801070), "\n";
echo $r->route(0x1F801070), "\n";
echo $r->route(0x1F801070), "\n";
echo $r->route(0x1F801070), "\n";
echo $r->route(0x1F801070), "\n";
echo $r->route(0x1F801070), "\n";
echo $r->route(0x1F801070), "\n";
?>
--EXPECT--
528486512
528486512
528486512
528486512
528486512
528486512
528486512
528486512
528486512
