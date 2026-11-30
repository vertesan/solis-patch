package com.github.vertesan.solis_patch.distribution

import android.content.Context
import android.net.Uri
import com.android.apksig.ApkSigner
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.math.BigInteger
import java.nio.charset.StandardCharsets
import java.nio.file.Files
import java.security.KeyPair
import java.security.KeyPairGenerator
import java.security.KeyStore
import java.security.PrivateKey
import java.security.cert.X509Certificate
import java.security.SecureRandom
import java.util.Date
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream
import org.bouncycastle.asn1.x500.X500Name
import org.bouncycastle.cert.jcajce.JcaX509CertificateConverter
import org.bouncycastle.cert.jcajce.JcaX509v3CertificateBuilder
import org.bouncycastle.jce.provider.BouncyCastleProvider
import org.bouncycastle.operator.jcajce.JcaContentSignerBuilder
import org.lsposed.patch.KeystoreSpec

/** Per-installation signing identity. The public LSPatch test key is never used. */
object SigningKey {
    private const val ALIAS: String = "solis-patch"

    @Synchronized
    private fun storeAndPassword(context: Context): Pair<File, String> {
        val directory = File(context.filesDir, "patcher-signing")
        ArchiveIO.mkdir(directory)
        val store = File(directory, "signing.store")
        val passwordFile = File(directory, "password.txt")
        if (store.exists() != passwordFile.exists())
            throw OperationException(Problem.SIGNING_IDENTITY)
        if (!store.exists()) {
            try {
                val random = SecureRandom()
                val secret = ByteArray(32)
                random.nextBytes(secret)
                val password: String =
                    android.util.Base64.encodeToString(secret, android.util.Base64.NO_WRAP)
                val generator: KeyPairGenerator = KeyPairGenerator.getInstance("RSA")
                generator.initialize(3072, random)
                val pair: KeyPair = generator.generateKeyPair()
                val now: Long = System.currentTimeMillis()
                val subject = X500Name("CN=Solis Patch local signing")
                val signer = JcaContentSignerBuilder("SHA256withRSA").build(pair.getPrivate())
                val certificate =
                    JcaX509CertificateConverter()
                        .setProvider(BouncyCastleProvider())
                        .getCertificate(
                            JcaX509v3CertificateBuilder(
                                    subject,
                                    BigInteger(160, random).add(BigInteger.ONE),
                                    Date(now - 86400000L),
                                    Date(now + 30L * 365 * 86400000L),
                                    subject,
                                    pair.getPublic(),
                                )
                                .build(signer)
                        )
                val keyStore: KeyStore = KeyStore.getInstance(KeyStore.getDefaultType())
                keyStore.load(null, password.toCharArray())
                keyStore.setKeyEntry(
                    ALIAS,
                    pair.getPrivate(),
                    password.toCharArray(),
                    arrayOf(certificate),
                )
                val pending = File(directory, "signing.pending")
                FileOutputStream(pending).use { output ->
                    keyStore.store(output, password.toCharArray())
                }
                Files.write(passwordFile.toPath(), password.toByteArray(StandardCharsets.UTF_8))
                if (!pending.renameTo(store)) throw OperationException(Problem.SIGNING_FAILED)
            } catch (exception: Exception) {
                throw OperationException(Problem.SIGNING_FAILED, cause = exception)
            }
        }
        val password =
            String(Files.readAllBytes(passwordFile.toPath()), StandardCharsets.UTF_8).trim()
        return store to password
    }

    fun get(context: Context): KeystoreSpec {
        val (store, password) = storeAndPassword(context)
        return KeystoreSpec.of(store, password, ALIAS, password)
    }

    fun apkSigner(context: Context): ApkSigner.SignerConfig {
        val (store, password) = storeAndPassword(context)
        val keys = KeyStore.getInstance(KeyStore.getDefaultType())
        store.inputStream().use { keys.load(it, password.toCharArray()) }
        val key = keys.getKey(ALIAS, password.toCharArray()) as PrivateKey
        val cert = keys.getCertificate(ALIAS) as X509Certificate
        return ApkSigner.SignerConfig.Builder(ALIAS, key, listOf(cert)).build()
    }

    /** Explicit user-requested backup: contains the private key and its password. */
    @Synchronized
    fun exportBackup(context: Context, destination: Uri) {
        get(context)
        val directory = File(context.filesDir, "patcher-signing")
        val stream = context.contentResolver.openOutputStream(destination) ?: throw OperationException(Problem.DOCUMENT)
        ZipOutputStream(stream).use { zip ->
            for (name in arrayOf("signing.store", "password.txt")) {
                zip.putNextEntry(ZipEntry(name))
                Files.copy(File(directory, name).toPath(), zip)
                zip.closeEntry()
            }
        }
    }
}
