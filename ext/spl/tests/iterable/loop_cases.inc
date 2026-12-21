<?php

/* Every case exists twice: "loop" has the closures in the call, so that the
 * compiler turns it into a loop, and "call" has them in variables, so that
 * the functions are called. */

use function iterable\{all, any, filter, map, reduce};

return [
    'foreach map' => [
        'loop' => function ($src) { foreach (map($src, fn($v, $k) => cb('map', $v, $k) * 2) as $k => $v) { out($k, $v); } },
        'call' => function ($src) { $f = fn($v, $k) => cb('map', $v, $k) * 2; foreach (map($src, $f) as $k => $v) { out($k, $v); } },
    ],
    'foreach map without key' => [
        'loop' => function ($src) { foreach (map($src, fn($v) => cb('map', $v) * 2) as $v) { out($v); } },
        'call' => function ($src) { $f = fn($v) => cb('map', $v) * 2; foreach (map($src, $f) as $v) { out($v); } },
    ],
    'foreach filter' => [
        'loop' => function ($src) { foreach (filter($src, fn($v, $k) => cb('filter', $v, $k) % 2) as $k => $v) { out($k, $v); } },
        'call' => function ($src) { $f = fn($v, $k) => cb('filter', $v, $k) % 2; foreach (filter($src, $f) as $k => $v) { out($k, $v); } },
    ],
    'foreach filter map filter' => [
        'loop' => function ($src) {
            foreach (filter(map(filter($src, fn($v) => cb('f1', $v) > 1), fn($v, $k) => cb('m', $v, $k) * 3), fn($v) => cb('f2', $v) % 2) as $k => $v) { out($k, $v); }
        },
        'call' => function ($src) {
            $f1 = fn($v) => cb('f1', $v) > 1; $m = fn($v, $k) => cb('m', $v, $k) * 3; $f2 = fn($v) => cb('f2', $v) % 2;
            foreach (filter(map(filter($src, $f1), $m), $f2) as $k => $v) { out($k, $v); }
        },
    ],
    'foreach with break' => [
        'loop' => function ($src) { foreach (map($src, fn($v) => cb('map', $v)) as $v) { if ($v === 2) { break; } out($v); } out('after'); },
        'call' => function ($src) { $f = fn($v) => cb('map', $v); foreach (map($src, $f) as $v) { if ($v === 2) { break; } out($v); } out('after'); },
    ],
    'foreach with continue' => [
        'loop' => function ($src) { foreach (filter($src, fn($v) => cb('filter', $v)) as $v) { if ($v === 2) { continue; } out($v); } },
        'call' => function ($src) { $f = fn($v) => cb('filter', $v); foreach (filter($src, $f) as $v) { if ($v === 2) { continue; } out($v); } },
    ],
    'foreach with return' => [
        'loop' => function ($src) { foreach (map(filter($src, fn($v) => cb('f', $v)), fn($v) => cb('m', $v)) as $k => $v) { if ($v === 2) { return "$k"; } } return 'end'; },
        'call' => function ($src) { $f = fn($v) => cb('f', $v); $m = fn($v) => cb('m', $v); foreach (map(filter($src, $f), $m) as $k => $v) { if ($v === 2) { return "$k"; } } return 'end'; },
    ],
    'foreach with return in try/finally' => [
        'loop' => function ($src) { try { foreach (map($src, fn($v) => cb('m', $v)) as $v) { if ($v === 2) { return 'r'; } } } finally { out('finally'); } },
        'call' => function ($src) { $m = fn($v) => cb('m', $v); try { foreach (map($src, $m) as $v) { if ($v === 2) { return 'r'; } } } finally { out('finally'); } },
    ],
    'nested foreach, break 2' => [
        'loop' => function ($src) {
            foreach ([10, 20] as $outer) { foreach (map($src, fn($v) => cb('m', $v) + $outer) as $v) { if ($v === 22) { break 2; } out($v); } }
        },
        'call' => function ($src) {
            foreach ([10, 20] as $outer) { $m = fn($v) => cb('m', $v) + $outer; foreach (map($src, $m) as $v) { if ($v === 22) { break 2; } out($v); } }
        },
    ],
    'foreach with list' => [
        'loop' => function ($src) { foreach (map($src, fn($v, $k) => [$k, cb('m', $v)]) as [$a, $b]) { out($a, $b); } },
        'call' => function ($src) { $m = fn($v, $k) => [$k, cb('m', $v)]; foreach (map($src, $m) as [$a, $b]) { out($a, $b); } },
    ],
    'foreach body throws' => [
        'loop' => function ($src) { foreach (filter($src, fn($v) => cb('f', $v)) as $v) { if ($v === 2) { throw new DomainException('body'); } } },
        'call' => function ($src) { $f = fn($v) => cb('f', $v); foreach (filter($src, $f) as $v) { if ($v === 2) { throw new DomainException('body'); } } },
    ],
    'callback throws' => [
        'loop' => function ($src) { foreach (map(filter($src, fn($v) => cb('f', $v)), fn($v) => $v === 2 ? throw new DomainException('cb') : cb('m', $v)) as $v) { out($v); } },
        'call' => function ($src) { $f = fn($v) => cb('f', $v); $m = fn($v) => $v === 2 ? throw new DomainException('cb') : cb('m', $v); foreach (map(filter($src, $f), $m) as $v) { out($v); } },
    ],
    'reduce' => [
        'loop' => fn($src) => reduce($src, fn($c, $v, $k) => cb('r', $c, $v, $k) . "|$k=$v", 'init'),
        'call' => function ($src) { $r = fn($c, $v, $k) => cb('r', $c, $v, $k) . "|$k=$v"; return reduce($src, $r, 'init'); },
    ],
    'reduce without initial and key' => [
        'loop' => fn($src) => reduce($src, fn($c, $v) => cb('r', $c, $v) + $v),
        'call' => function ($src) { $r = fn($c, $v) => cb('r', $c, $v) + $v; return reduce($src, $r); },
    ],
    'reduce of a chain' => [
        'loop' => fn($src) => reduce(map(filter($src, fn($v) => cb('f', $v) % 2), fn($v) => cb('m', $v) * 10), fn($c, $v) => cb('r', $c, $v) + $v, 0),
        'call' => function ($src) { $f = fn($v) => cb('f', $v) % 2; $m = fn($v) => cb('m', $v) * 10; $r = fn($c, $v) => cb('r', $c, $v) + $v; return reduce(map(filter($src, $f), $m), $r, 0); },
    ],
    'reduce callback throws' => [
        'loop' => fn($src) => reduce($src, fn($c, $v) => $v === 2 ? throw new DomainException('cb') : cb('r', $c, $v), 0),
        'call' => function ($src) { $r = fn($c, $v) => $v === 2 ? throw new DomainException('cb') : cb('r', $c, $v); return reduce($src, $r, 0); },
    ],
    'any' => [
        'loop' => fn($src) => any($src, fn($v, $k) => cb('any', $v, $k) === 2),
        'call' => function ($src) { $f = fn($v, $k) => cb('any', $v, $k) === 2; return any($src, $f); },
    ],
    'any, no match' => [
        'loop' => fn($src) => any($src, fn($v) => cb('any', $v) === 'none'),
        'call' => function ($src) { $f = fn($v) => cb('any', $v) === 'none'; return any($src, $f); },
    ],
    'all' => [
        'loop' => fn($src) => all($src, fn($v) => cb('all', $v) < 2),
        'call' => function ($src) { $f = fn($v) => cb('all', $v) < 2; return all($src, $f); },
    ],
    'all of a chain' => [
        'loop' => fn($src) => all(map(filter($src, fn($v) => cb('f', $v) !== 1), fn($v) => cb('m', $v)), fn($v, $k) => cb('all', $v, $k) > 0),
        'call' => function ($src) { $f = fn($v) => cb('f', $v) !== 1; $m = fn($v) => cb('m', $v); $a = fn($v, $k) => cb('all', $v, $k) > 0; return all(map($filtered = filter($src, $f), $m), $a); },
    ],
    'closure with use and static' => [
        'loop' => function ($src) { $n = 5; return reduce(map($src, static function ($v) use ($n) { return cb('m', $v) + $n; }), function ($c, $v) { return $c + $v; }, 0); },
        'call' => function ($src) { $n = 5; $m = static function ($v) use ($n) { return cb('m', $v) + $n; }; $r = function ($c, $v) { return $c + $v; }; return reduce(map($src, $m), $r, 0); },
    ],
    'func_get_args sees the key' => [
        'loop' => function ($src) { foreach (map($src, fn($v) => cb('m', ...func_get_args())) as $v) { out($v); } },
        'call' => function ($src) { $m = fn($v) => cb('m', ...func_get_args()); foreach (map($src, $m) as $v) { out($v); } },
    ],
    'variadic callback' => [
        'loop' => fn($src) => reduce($src, fn(...$args) => cb('r', ...$args), 0),
        'call' => function ($src) { $r = fn(...$args) => cb('r', ...$args); return reduce($src, $r, 0); },
    ],
    'parameter with a type' => [
        'loop' => function ($src) { foreach (map($src, fn(string $v) => cb('m', $v)) as $v) { out($v); } },
        'call' => function ($src) { $m = fn(string $v) => cb('m', $v); foreach (map($src, $m) as $v) { out($v); } },
    ],
    'by-reference parameter' => [
        'loop' => function ($src) { foreach (map($src, function (&$v) { return cb('m', $v); }) as $v) { out($v); } },
        'call' => function ($src) { $m = function (&$v) { return cb('m', $v); }; foreach (map($src, $m) as $v) { out($v); } },
    ],
    'first-class callable' => [
        'loop' => function ($src) { foreach (map($src, twice(...)) as $v) { out($v); } },
        'call' => function ($src) { $m = twice(...); foreach (map($src, $m) as $v) { out($v); } },
    ],
    'internal first-class callable' => [
        'loop' => function ($src) { foreach (map($src, strval(...)) as $v) { out($v); } },
        'call' => function ($src) { $m = strval(...); foreach (map($src, $m) as $v) { out($v); } },
    ],
    'callback modifies the source' => [
        'loop' => function ($src) { if (!is_array($src)) { return 'skipped'; } foreach (map($src, function ($v) use (&$src) { $src[] = 99; return $v; }) as $v) { out($v); } },
        'call' => function ($src) { if (!is_array($src)) { return 'skipped'; } $m = function ($v) use (&$src) { $src[] = 99; return $v; }; foreach (map($src, $m) as $v) { out($v); } },
    ],
];
