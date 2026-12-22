//! Engine kernels written in Rust, and the cxx bridge the C++ engine calls
//! them through. CMake builds the C++ side of the bridge as engine_rs_cxx
//! (src/rust/CMakeLists.txt); C++ includes "engine_rs_cxx/lib.h".
//!
//! The decoders fill a buffer C++ allocated: a vector Rust returned would
//! have to be copied into a C++ one. C++ wraps them into functions that
//! return the vector (engine/codec/lcw.h, lcw_uncompress.h).

pub mod adpcm;
pub mod blowfish;
pub mod lcw;
pub mod pk;
pub mod sha1;
pub mod vq;
pub mod westwood_audio;
pub mod xor_delta;

use blowfish::Blowfish;

#[cxx::bridge(namespace = "engine_rs")]
mod ffi {
    /// adpcm::State, as C++ sees it.
    struct ImaAdpcmState {
        predictor: i16,
        step_index: u8,
    }

    extern "Rust" {
        /// The tables a Blowfish key expands to; see blowfish::Blowfish.
        type Blowfish;

        /// Expands a key of 1 to 56 bytes. Aborts on any other length.
        fn blowfish_new(key: &[u8]) -> Box<Blowfish>;

        /// Replaces the key of `cipher`, which saves allocating new tables
        /// and wiping the old. Aborts as blowfish_new does.
        fn blowfish_set_key(cipher: &mut Blowfish, key: &[u8]);

        /// Encrypts whole 8-byte blocks and copies a trailing partial one.
        /// Aborts if `dest` is shorter than `source`.
        fn blowfish_encrypt(cipher: &Blowfish, source: &[u8], dest: &mut [u8]);

        /// As blowfish_encrypt, in the buffer the data is in.
        fn blowfish_encrypt_in_place(cipher: &Blowfish, data: &mut [u8]);

        /// Decrypts whole 8-byte blocks and copies a trailing partial one.
        /// Aborts if `dest` is shorter than `source`.
        fn blowfish_decrypt(cipher: &Blowfish, source: &[u8], dest: &mut [u8]);

        /// As blowfish_decrypt, in the buffer the data is in.
        fn blowfish_decrypt_in_place(cipher: &Blowfish, data: &mut [u8]);

        /// Decodes IMA ADPCM into two samples per byte; see
        /// adpcm::decode_samples.
        fn ima_adpcm_decode_samples(state: &mut ImaAdpcmState, source: &[u8], dest: &mut [i16]);

        /// Decodes IMA ADPCM into little-endian sample bytes; see
        /// adpcm::decode_bytes.
        fn ima_adpcm_decode_bytes(
            state: &mut ImaAdpcmState,
            source: &[u8],
            dest: &mut [u8],
        ) -> bool;

        /// Decodes IMA ADPCM stored in its own output buffer; see
        /// adpcm::decode_bytes_in_place. Aborts if the ranges do not fit.
        fn ima_adpcm_decode_bytes_in_place(
            state: &mut ImaAdpcmState,
            buffer: &mut [u8],
            source_start: usize,
            source_len: usize,
            dest_len: usize,
        ) -> bool;

        /// Returns the number of samples a Westwood 8-bit block decodes to,
        /// or -1 if it is malformed, as cxx has no Option; see
        /// westwood_audio::decoded_len.
        fn westwood_audio_decoded_len(block: &[u8]) -> isize;

        /// Decodes a Westwood 8-bit block into `dest`, which must be the
        /// length westwood_audio_decoded_len gave. Returns whether it fitted.
        fn westwood_audio_decode(block: &[u8], dest: &mut [u8]) -> bool;

        /// Decodes an LCW stream leniently; see lcw::uncompress_into.
        fn lcw_uncompress(source: &[u8], dest: &mut [u8]) -> usize;

        /// Decodes an LCW stream stored in its own output buffer; see
        /// lcw::uncompress_in_place. Aborts if the ranges do not fit.
        fn lcw_uncompress_in_place(
            buffer: &mut [u8],
            source_start: usize,
            source_len: usize,
            dest_len: usize,
        ) -> usize;

        /// Decodes an LCW stream strictly; see lcw::uncompress_bounded_into.
        /// Returns -1 if it is malformed, as cxx has no Option.
        fn lcw_uncompress_bounded(source: &[u8], dest: &mut [u8]) -> i32;

        /// Compresses into one LCW stream; see lcw::compress.
        fn lcw_compress(input: &[u8]) -> Vec<u8>;

        /// Decodes a DER integer into a 2048-bit register, or leaves the
        /// register alone if it is malformed; see pk::der_decode.
        fn pk_der_decode(input: &[u8], number: &mut [u8; 256]);

        /// Encodes a register as a DER integer at the front of `output` and
        /// returns its length, at most 260; see pk::der_encode. Aborts if
        /// `output` is too short.
        fn pk_der_encode(number: &[u8; 256], output: &mut [u8]) -> usize;

        /// Returns the number of significant bits of a register.
        fn pk_bit_count(number: &[u8; 256]) -> usize;

        /// Raises the block in `input` to `exponent` under `modulus` and
        /// fills `output` with the low bytes of the result; see
        /// pk::crypt_block.
        fn pk_crypt_block(
            exponent: &[u8; 256],
            modulus: &[u8; 256],
            input: &[u8],
            output: &mut [u8],
        );

        /// Makes a key pair from two primes of `prime_bits` bits, with all
        /// its randomness derived from `seed`; see pk::generate. Aborts if
        /// `prime_bits` is outside 32..=1024.
        fn pk_generate(
            seed: &[u8],
            prime_bits: usize,
            modulus: &mut [u8; 256],
            fast_exponent: &mut [u8; 256],
            slow_exponent: &mut [u8; 256],
        );

        /// Compresses whole 64-byte blocks into a SHA-1 state; see
        /// sha1::compress.
        fn sha1_compress(state: &mut [u32; 5], blocks: &[u8]);

        /// Decodes a VQ movie frame; see vq::decode_frame.
        #[allow(clippy::too_many_arguments)]
        fn vq_decode_frame(
            codebook: &[u8],
            pointers: &[u8],
            buffer: &mut [u8],
            blocks_per_row: usize,
            block_rows: usize,
            stride: usize,
            block_height: usize,
            solid_marker: u8,
        );

        /// Applies an XOR delta to the rows of an image; see
        /// xor_delta::apply.
        fn xor_delta_apply(
            target: &mut [u8],
            delta: &[u8],
            width: usize,
            stride: usize,
            copy: bool,
        );
    }
}

fn lcw_uncompress(source: &[u8], dest: &mut [u8]) -> usize {
    lcw::uncompress_into(source, dest)
}

fn lcw_uncompress_in_place(
    buffer: &mut [u8],
    source_start: usize,
    source_len: usize,
    dest_len: usize,
) -> usize {
    lcw::uncompress_in_place(buffer, source_start, source_len, dest_len)
}

fn lcw_uncompress_bounded(source: &[u8], dest: &mut [u8]) -> i32 {
    // A size that does not fit is -1 too; no LCW buffer comes near it.
    lcw::uncompress_bounded_into(source, dest)
        .and_then(|size| i32::try_from(size).ok())
        .unwrap_or(-1)
}

fn lcw_compress(input: &[u8]) -> Vec<u8> {
    lcw::compress(input)
}

fn xor_delta_apply(target: &mut [u8], delta: &[u8], width: usize, stride: usize, copy: bool) {
    xor_delta::apply(target, delta, width, stride, copy);
}

/// Runs `decode` on the bridge's copy of the state and stores the result.
fn with_adpcm_state<R>(
    state: &mut ffi::ImaAdpcmState,
    decode: impl FnOnce(&mut adpcm::State) -> R,
) -> R {
    let mut inner = adpcm::State {
        predictor: state.predictor,
        step_index: state.step_index,
    };
    let result = decode(&mut inner);
    state.predictor = inner.predictor;
    state.step_index = inner.step_index;
    result
}

fn ima_adpcm_decode_samples(state: &mut ffi::ImaAdpcmState, source: &[u8], dest: &mut [i16]) {
    with_adpcm_state(state, |state| adpcm::decode_samples(state, source, dest));
}

fn ima_adpcm_decode_bytes(state: &mut ffi::ImaAdpcmState, source: &[u8], dest: &mut [u8]) -> bool {
    with_adpcm_state(state, |state| adpcm::decode_bytes(state, source, dest))
}

fn ima_adpcm_decode_bytes_in_place(
    state: &mut ffi::ImaAdpcmState,
    buffer: &mut [u8],
    source_start: usize,
    source_len: usize,
    dest_len: usize,
) -> bool {
    with_adpcm_state(state, |state| {
        adpcm::decode_bytes_in_place(state, buffer, source_start, source_len, dest_len)
    })
}

fn westwood_audio_decoded_len(block: &[u8]) -> isize {
    // A slice is never longer than isize::MAX, and a block decodes to at most
    // 64 samples a byte, so only an absurd block could fail to fit.
    westwood_audio::decoded_len(block)
        .and_then(|len| isize::try_from(len).ok())
        .unwrap_or(-1)
}

fn westwood_audio_decode(block: &[u8], dest: &mut [u8]) -> bool {
    westwood_audio::decode_into(block, dest) == Some(dest.len())
}

#[allow(clippy::too_many_arguments)]
fn vq_decode_frame(
    codebook: &[u8],
    pointers: &[u8],
    buffer: &mut [u8],
    blocks_per_row: usize,
    block_rows: usize,
    stride: usize,
    block_height: usize,
    solid_marker: u8,
) {
    vq::decode_frame(
        codebook,
        pointers,
        buffer,
        blocks_per_row,
        block_rows,
        stride,
        block_height,
        solid_marker,
    );
}

fn sha1_compress(state: &mut [u32; 5], blocks: &[u8]) {
    sha1::compress(state, blocks);
}

fn blowfish_new(key: &[u8]) -> Box<Blowfish> {
    Box::new(Blowfish::new(key).expect("a Blowfish key is 1 to 56 bytes"))
}

fn blowfish_set_key(cipher: &mut Blowfish, key: &[u8]) {
    assert!(cipher.set_key(key), "a Blowfish key is 1 to 56 bytes");
}

fn blowfish_encrypt(cipher: &Blowfish, source: &[u8], dest: &mut [u8]) {
    cipher.encrypt(source, dest);
}

fn blowfish_encrypt_in_place(cipher: &Blowfish, data: &mut [u8]) {
    cipher.encrypt_in_place(data);
}

fn blowfish_decrypt(cipher: &Blowfish, source: &[u8], dest: &mut [u8]) {
    cipher.decrypt(source, dest);
}

fn blowfish_decrypt_in_place(cipher: &Blowfish, data: &mut [u8]) {
    cipher.decrypt_in_place(data);
}

fn pk_der_decode(input: &[u8], number: &mut [u8; 256]) {
    pk::der_decode(input, number);
}

fn pk_der_encode(number: &[u8; 256], output: &mut [u8]) -> usize {
    let (encoded, len) = pk::der_encode(number);
    output[..len].copy_from_slice(&encoded[..len]);
    len
}

fn pk_bit_count(number: &[u8; 256]) -> usize {
    pk::bit_count(number)
}

fn pk_crypt_block(exponent: &[u8; 256], modulus: &[u8; 256], input: &[u8], output: &mut [u8]) {
    pk::crypt_block(exponent, modulus, input, output);
}

fn pk_generate(
    seed: &[u8],
    prime_bits: usize,
    modulus: &mut [u8; 256],
    fast_exponent: &mut [u8; 256],
    slow_exponent: &mut [u8; 256],
) {
    let pair = pk::generate(seed, prime_bits).expect("primes of 32 to 1024 bits");
    *modulus = pair.modulus;
    *fast_exponent = pair.fast_exponent;
    *slow_exponent = pair.slow_exponent;
}
