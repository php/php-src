--TEST--
GH-26163 (Use-after-free when a stream filter reads from its stream during stream_filter_append())
--FILE--
<?php
class ChunkWrapper {
    public $context;
    private int $reads = 0;

    public function stream_open($path, $mode, $options, &$opened_path) {
        return true;
    }

    public function stream_read($count) {
        return str_repeat((string) $this->reads++, 5000);
    }

    public function stream_eof() {
        return false;
    }
}

class ReadingFilter extends php_user_filter {
    private bool $nested = false;

    public function filter($in, $out, &$consumed, $closing): int {
        if ($this->nested) {
            while ($bucket = stream_bucket_make_writeable($in)) {
                $consumed += $bucket->datalen;
                stream_bucket_append($out, $bucket);
            }
            return PSFS_PASS_ON;
        }
        $this->nested = true;
        fread($this->stream, 20000);
        $this->nested = false;
        var_dump(count_chars(stream_bucket_make_writeable($in)->data, 3));
        return PSFS_FEED_ME;
    }
}

stream_wrapper_register('chunk', ChunkWrapper::class);
stream_filter_register('reading', ReadingFilter::class);
$fp = fopen('chunk://', 'r');
fread($fp, 1);
stream_filter_append($fp, 'reading', STREAM_FILTER_READ);
?>
--EXPECT--
string(1) "0"
