--TEST--
GH-25957: hash_update_stream() and hash_update_file() with a HashContext finalized during the read
--FILE--
<?php
function finalize(string $where): void {
    global $ctx, $finalizeIn;
    if ($finalizeIn === $where) {
        $finalizeIn = null;
        hash_final($ctx);
    }
}

class Wrapper {
    public $context;
    private bool $eof = false;

    public function stream_open($path, $mode, $options, &$opened_path): bool {
        finalize("stream_open");
        return true;
    }

    public function stream_read($count): string {
        finalize("stream_read");
        $this->eof = true;
        return "data";
    }

    public function stream_eof(): bool {
        return $this->eof;
    }

    public function stream_close(): void {
        echo "stream_close\n";
    }
}

class Filter extends php_user_filter {
    public function filter($in, $out, &$consumed, bool $closing): int {
        while ($bucket = stream_bucket_make_writeable($in)) {
            finalize("filter");
            $consumed += $bucket->datalen;
            stream_bucket_append($out, $bucket);
        }
        return PSFS_PASS_ON;
    }
}

stream_wrapper_register("finalize", Wrapper::class);
stream_filter_register("finalize", Filter::class);

echo "hash_update_stream(), stream_read():\n";
$ctx = hash_init("md5");
$finalizeIn = "stream_read";
$fp = fopen("finalize://", "r");
try {
    var_dump(hash_update_stream($ctx, $fp));
} catch (TypeError $e) {
    echo $e::class, ": ", $e->getMessage(), PHP_EOL;
}
fclose($fp);

echo "\nhash_update_stream(), php_user_filter:\n";
$ctx = hash_init("md5");
$finalizeIn = "filter";
$fp = fopen("php://memory", "w+");
fwrite($fp, "data");
rewind($fp);
stream_filter_append($fp, "finalize", STREAM_FILTER_READ);
try {
    var_dump(hash_update_stream($ctx, $fp));
} catch (TypeError $e) {
    echo $e::class, ": ", $e->getMessage(), PHP_EOL;
}
fclose($fp);

echo "\nhash_update_file(), stream_read():\n";
$ctx = hash_init("md5");
$finalizeIn = "stream_read";
try {
    var_dump(hash_update_file($ctx, "finalize://"));
} catch (TypeError $e) {
    echo $e::class, ": ", $e->getMessage(), PHP_EOL;
}

echo "\nhash_update_file(), stream_open():\n";
$ctx = hash_init("md5");
$finalizeIn = "stream_open";
try {
    var_dump(hash_update_file($ctx, "finalize://"));
} catch (TypeError $e) {
    echo $e::class, ": ", $e->getMessage(), PHP_EOL;
}
?>
--EXPECT--
hash_update_stream(), stream_read():
TypeError: hash_update_stream(): Argument #1 ($context) must be a valid, non-finalized HashContext
stream_close

hash_update_stream(), php_user_filter:
TypeError: hash_update_stream(): Argument #1 ($context) must be a valid, non-finalized HashContext

hash_update_file(), stream_read():
stream_close
TypeError: hash_update_file(): Argument #1 ($context) must be a valid, non-finalized HashContext

hash_update_file(), stream_open():
stream_close
TypeError: hash_update_file(): Argument #1 ($context) must be a valid, non-finalized HashContext
