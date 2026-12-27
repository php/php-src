<?php

/*
  +----------------------------------------------------------------------+
  | Copyright Vincent Jardin 2021 - 2026 vjardin@free.fr                 |
  +----------------------------------------------------------------------+
  | This source file is subject to the Modified BSD License that is      |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at <https://www.php.net/license/>.        |
  |                                                                      |
  | SPDX-License-Identifier: BSD-3-Clause                                |
  +----------------------------------------------------------------------+
  | Author: Vincent Jardin <vjardin@free.fr>                             |
  +----------------------------------------------------------------------+
*/

/**
 * SoftHSM token and the OpenSSL configuration of a PKCS#11 provider that uses it.
 *
 * OpenSSL reads its configuration when PHP starts, so the token is available only to the code that
 * is passed to run().
 *
 * The OpenSSL provider is
 *  - pkcs11prov (https://github.com/OpenSC/libp11)
 *  - pkcs11 (https://github.com/latchset/pkcs11-provider).
 * OPENSSL_MODULES has to be set if it is not in the default directory of OpenSSL modules.
 */
class Pkcs11Token
{
    const LABEL = 'PHP token';
    const PIN = '1234';

    private string $dir;

    /** @param string $name unique name of the directory for the token */
    public function __construct(string $name)
    {
        self::clean($name);
        $this->dir = self::getDirectory($name);
        mkdir("$this->dir/tokens", 0700, true);

        file_put_contents("$this->dir/softhsm2.conf", "directories.tokendir = $this->dir/tokens\n");
        putenv("SOFTHSM2_CONF=$this->dir/softhsm2.conf");

        $module = self::findModule();
        file_put_contents("$this->dir/openssl.cnf", <<<CONFIG
            openssl_conf = openssl_init

            [openssl_init]
            providers = providers

            [providers]
            default = default_provider
            pkcs11prov = pkcs11prov_provider
            pkcs11 = pkcs11_provider

            [default_provider]
            activate = 1

            [pkcs11prov_provider]
            pkcs11_module = $module
            debug_level = 0
            activate = 1

            [pkcs11_provider]
            pkcs11-module-path = $module
            pkcs11-module-load-behavior = early
            pkcs11-module-quirks = no-deinit no-operation-state
            activate = 1

            [req]
            distinguished_name = req_distinguished_name

            [req_distinguished_name]
            CONFIG);

        self::softhsm('--init-token', '--free', '--label', self::LABEL, '--so-pin', '12345678');
    }

    public static function skipIfNotSupported(): void
    {
        if (OPENSSL_VERSION_NUMBER < 0x30000000) {
            die('skip OpenSSL 3.0 or later is required');
        }
        if (PHP_OS_FAMILY === 'Windows') {
            die('skip not for Windows');
        }
        if (self::findCommand('softhsm2-util') === null || self::findModule() === null) {
            die('skip SoftHSM is not installed');
        }
        if (!self::canImportCertificate() && self::findCommand('pkcs11-tool') === null) {
            die('skip pkcs11-tool is not installed');
        }

        $name = 'pkcs11_token_skipif_' . getmypid();
        $token = new self($name);
        ob_start();
        $token->run(<<<'CODE'
            <?php
            openssl_pkey_get_public('pkcs11:object=none');
            while ($error = openssl_error_string()) {
                echo $error, "\n";
            }
            CODE);
        $errors = ob_get_clean();
        self::clean($name);
        if (str_contains($errors, 'STORE routines::unsupported')) {
            die('skip there is no OpenSSL provider for PKCS#11');
        }
    }

    public static function clean(string $name): void
    {
        $dir = self::getDirectory($name);
        if (!is_dir($dir)) {
            return;
        }
        $files = new RecursiveIteratorIterator(
            new RecursiveDirectoryIterator($dir, FilesystemIterator::SKIP_DOTS),
            RecursiveIteratorIterator::CHILD_FIRST
        );
        foreach ($files as $file) {
            $file->isDir() ? rmdir($file->getPathname()) : unlink($file->getPathname());
        }
        rmdir($dir);
    }

    /** Import the private and the public key from a PEM file. */
    public function importKey(string $file, string $label, string $id): void
    {
        self::softhsm('--import', $file, '--token', self::LABEL, '--label', $label, '--id', $id);
    }

    /** Import the certificate from a PEM file. */
    public function importCertificate(string $file, string $label, string $id): void
    {
        if (self::canImportCertificate()) {
            self::softhsm(
                '--import', $file, '--import-type', 'cert', '--token', self::LABEL,
                '--label', $label, '--id', $id
            );
            return;
        }

        openssl_x509_export('file://' . $file, $pem);
        file_put_contents("$this->dir/cert.der", base64_decode(preg_replace('/^-.*$/m', '', $pem)));
        self::exec([
            'pkcs11-tool', '--module', self::findModule(), '--token-label', self::LABEL, '--login',
            '--pin', self::PIN, '--write-object', "$this->dir/cert.der", '--type', 'cert',
            '--label', $label, '--id', $id,
        ]);
    }

    /**
     * Run PHP code that can use the token and print its output.
     *
     * Only this process gets the configuration. The tools of SoftHSM use OpenSSL too, so they would
     * load the provider, which loads SoftHSM again.
     */
    public function run(string $code, string $args = ''): void
    {
        file_put_contents("$this->dir/run.php", $code);
        passthru(sprintf(
            'OPENSSL_CONF=%s %s %s %s %s',
            escapeshellarg("$this->dir/openssl.cnf"),
            escapeshellarg(PHP_BINARY),
            getenv('TEST_PHP_EXTRA_ARGS'),
            $args,
            escapeshellarg("$this->dir/run.php")
        ));
    }

    private static function getDirectory(string $name): string
    {
        return __DIR__ . DIRECTORY_SEPARATOR . "$name.tmp";
    }

    private static function findCommand(string $command): ?string
    {
        foreach (explode(PATH_SEPARATOR, getenv('PATH')) as $dir) {
            if (is_executable("$dir/$command")) {
                return realpath("$dir/$command");
            }
        }

        return null;
    }

    /** Find the SoftHSM library that belongs to softhsm2-util. */
    private static function findModule(): ?string
    {
        $prefix = dirname(self::findCommand('softhsm2-util'), 2);
        foreach (['lib/softhsm', 'lib64/softhsm', 'lib64/pkcs11'] as $dir) {
            foreach (['so', 'dylib'] as $extension) {
                if (is_file("$prefix/$dir/libsofthsm2.$extension")) {
                    return "$prefix/$dir/libsofthsm2.$extension";
                }
            }
        }

        return null;
    }

    /** SoftHSM can import certificates since version 2.7. */
    private static function canImportCertificate(): bool
    {
        return str_contains(shell_exec('softhsm2-util --help'), '--import-type');
    }

    private static function softhsm(string ...$args): void
    {
        self::exec(['softhsm2-util', '--module', self::findModule(), '--pin', self::PIN, ...$args]);
    }

    private static function exec(array $command): void
    {
        exec(implode(' ', array_map('escapeshellarg', $command)) . ' 2>&1', $output, $status);
        if ($status !== 0) {
            throw new RuntimeException("$command[0] failed: " . implode("\n", $output));
        }
    }
}
