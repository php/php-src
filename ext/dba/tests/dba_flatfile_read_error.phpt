--TEST--
DBA FlatFile handler safely handles php_stream_read() returning -1 on I/O errors
--EXTENSIONS--
dba
--SKIPIF--
<?php
require_once __DIR__ . '/setup/setup_dba_tests.inc';
check_skip('flatfile');
?>
--FILE--
<?php

class FailingFlatfileStream {
    public $context;
    public static array $chunks = [];
    public static int $writes = 0;
    private int $index = 0;
    private $tmp;

    public function stream_open(string $path, string $mode, int $options, ?string &$opened_path): bool {
        $this->tmp = tmpfile();
        return $this->tmp !== false;
    }

    public function stream_close(): void {
        if (is_resource($this->tmp)) {
            fclose($this->tmp);
        }
    }

    public function stream_cast(int $cast_as) {
        return $this->tmp;
    }

    public function stream_seek(int $offset, int $whence = SEEK_SET): bool {
        return true;
    }

    public function stream_tell(): int {
        return 0;
    }

    public function stream_eof(): bool {
        return false;
    }

    public function stream_stat(): array {
        return [];
    }

    public function stream_read(int $count): string|false {
        if (!array_key_exists($this->index, self::$chunks)) {
            return false;
        }
        return self::$chunks[$this->index++];
    }

    public function stream_write(string $data): int {
        self::$writes++;
        return strlen($data);
    }

    public function stream_flush(): bool {
        return true;
    }
}

stream_wrapper_register('failflat', FailingFlatfileStream::class);

// 1. Failing read on firstkey
FailingFlatfileStream::$chunks = ["5\n", false];
$db = dba_open('failflat://test1', 'r-', 'flatfile');
var_dump(dba_firstkey($db));
dba_close($db);

// 2. Failing read on nextkey (first entry succeeds, second key read fails)
FailingFlatfileStream::$chunks = ["1\n", "a", "1\n", "x", "5\n", false];
$db = dba_open('failflat://test2', 'r-', 'flatfile');
var_dump(dba_firstkey($db));
var_dump(dba_nextkey($db));
dba_close($db);

// 3. Failing read on fetch value after matching key
FailingFlatfileStream::$chunks = ["1\n", "k", "5\n", false];
$db = dba_open('failflat://test3', 'r-', 'flatfile');
var_dump(dba_fetch('k', $db));
dba_close($db);

// 4. Failing read on exists value after matching key
FailingFlatfileStream::$chunks = ["1\n", "k", "5\n", false];
$db = dba_open('failflat://test4', 'r-', 'flatfile');
var_dump(dba_exists('k', $db));
dba_close($db);

// 5. Failing read during insert must abort instead of inserting a duplicate key
FailingFlatfileStream::$chunks = ["1\n", "a", "1\n", "x", "5\n", false];
FailingFlatfileStream::$writes = 0;
$db = dba_open('failflat://test5', 'w-', 'flatfile');
var_dump(dba_insert('k', 'v', $db));
var_dump(FailingFlatfileStream::$writes);
dba_close($db);

// 6. Failing read during replace must abort instead of overwriting at current position
FailingFlatfileStream::$chunks = ["1\n", "a", "1\n", "x", "5\n", false];
FailingFlatfileStream::$writes = 0;
$db = dba_open('failflat://test6', 'w-', 'flatfile');
var_dump(dba_replace('k', 'v', $db));
var_dump(FailingFlatfileStream::$writes);
dba_close($db);

// 7. Failing read on the length line during insert must abort
FailingFlatfileStream::$chunks = ["1\n", "a", "1\n", "x", false];
FailingFlatfileStream::$writes = 0;
$db = dba_open('failflat://test7', 'w-', 'flatfile');
var_dump(dba_insert('k', 'v', $db));
var_dump(FailingFlatfileStream::$writes);
dba_close($db);

// 8. Failing read on the length line during replace must abort
FailingFlatfileStream::$chunks = ["1\n", "a", "1\n", "x", false];
FailingFlatfileStream::$writes = 0;
$db = dba_open('failflat://test8', 'w-', 'flatfile');
var_dump(dba_replace('k', 'v', $db));
var_dump(FailingFlatfileStream::$writes);
dba_close($db);

echo "Done\n";
?>
--EXPECTF--
bool(false)
string(1) "a"
bool(false)
bool(false)
bool(false)

Warning: dba_insert(): Operation not possible in %s on line %d
bool(false)
int(0)

Warning: dba_replace(): Operation not possible in %s on line %d
bool(false)
int(0)

Warning: dba_insert(): Operation not possible in %s on line %d
bool(false)
int(0)

Warning: dba_replace(): Operation not possible in %s on line %d
bool(false)
int(0)
Done
