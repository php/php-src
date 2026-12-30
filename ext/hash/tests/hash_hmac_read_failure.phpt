--TEST--
Hash: HMAC when reading the stream fails
--FILE--
<?php

class FailingRead
{
    public $context;
    private int $reads = 0;

    public function stream_open(string $path, string $mode, int $options, ?string &$opened_path): bool
    {
        return true;
    }

    public function stream_read(int $count): string|false
    {
        return $this->reads++ === 0 ? 'partial' : false;
    }

    public function stream_eof(): bool
    {
        return false;
    }
}

stream_wrapper_register('failing', FailingRead::class);

$key = 'secret';

foreach (hash_hmac_algos() as $algo) {
    if (hash_hmac_file($algo, 'failing://x', $key) !== false) {
        echo "$algo: read failure not reported\n";
    }
    if (hash_hmac_file($algo, __FILE__, $key) !== hash_hmac($algo, file_get_contents(__FILE__), $key)) {
        echo "$algo: wrong HMAC after a failed read\n";
    }
}

$ctx = hash_init('sha256', HASH_HMAC, $key);
var_dump(hash_update_file($ctx, 'failing://x'));
$copy = hash_copy($ctx);
unset($ctx);
var_dump(hash_final($copy) === hash_hmac('sha256', 'partial', $key));

$abandoned = hash_init('sha256', HASH_HMAC, $key);
hash_update($abandoned, 'data');
unset($abandoned);

echo "Done\n";

?>
--EXPECT--
bool(false)
bool(true)
Done
