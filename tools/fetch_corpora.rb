#!/usr/bin/env ruby
# frozen_string_literal: true

# Quendor public corpus fetcher (P0 policy stub).
# Downloads ONLY allowlisted public URLs into a gitignored cache.
# Never commits story files; never fetches known commercial Infocom dumps.
#
# Usage:
#   ruby tools/fetch_corpora.rb
#   ruby tools/fetch_corpora.rb --fetch

require "digest"
require "fileutils"
require "open-uri"
require "uri"

CACHE_ROOT = File.expand_path("../cache/corpora", __dir__)

ALLOWLIST = [
  {
    name: "czech_0_8.zip",
    url: "https://ifarchive.org/if-archive/infocom/interpreters/tools/czech_0_8.zip",
    sha256: "d0795723e98563050575c4d3c08fdd29ade2543e132d8190255763e3bf6fef6a"
  },
  {
    name: "praxix.zip",
    url: "https://ifarchive.org/if-archive/infocom/interpreters/tools/praxix.zip",
    sha256: "c654d656fb426ae1b386e5ab9c44cc5062eade4a8c3bce69c9e61191221501ad"
  },
  {
    name: "strictz.z5",
    url: "https://ifarchive.org/if-archive/infocom/interpreters/tools/strictz.z5",
    sha256: "2a15122eded657266ea2df07880663c7462d20f263170ede655826d6a52d1cfb"
  }
].freeze

DENY_NAMES = %w[
  zork deadline suspect witness ballyhoo trinity bureaucracy amfv
  sherlock hitchhiker leather moonmist plundered seastalker
  spellbreaker starcross stationfall suspended
].freeze

def commercial_stem?(name)
  stem = name.sub(/\.(z[1-8]|dat|zip|blorb|zblorb)\z/i, "")
  DENY_NAMES.any? { |n| stem.downcase.start_with?(n) }
end

def deny?(basename)
  commercial_stem?(basename)
end

def plan
  puts "Cache root: #{CACHE_ROOT}"
  ALLOWLIST.each do |entry|
    base = File.basename(URI.parse(entry[:url]).path)
    status = deny?(base) ? "DENIED" : "ok"
    puts "  [#{status}] #{entry[:name]} <= #{entry[:url]}"
  end
end

def fetch!
  FileUtils.mkdir_p(CACHE_ROOT)
  ALLOWLIST.each do |entry|
    uri = URI.parse(entry[:url])
    base = File.basename(uri.path)
    raise "Denylist hit: #{base}" if deny?(base)

    dest = File.join(CACHE_ROOT, entry[:name])
    if File.exist?(dest)
      data = File.binread(dest)
      if entry[:sha256]
        got = Digest::SHA256.hexdigest(data)
        raise "sha256 mismatch for existing #{entry[:name]}: #{got}" unless got.casecmp?(entry[:sha256])
      end
      puts "skip (exists, hash ok): #{dest}"
      next
    end

    puts "fetch #{entry[:url]} -> #{dest}"
    URI.open(uri) do |io|
      data = io.read
      if entry[:sha256]
        got = Digest::SHA256.hexdigest(data)
        raise "sha256 mismatch for #{entry[:name]}: #{got}" unless got.casecmp?(entry[:sha256])
      end
      File.binwrite(dest, data)
    end
  end
  puts "Done. cache/corpora is gitignored; do not commit downloads."
end

if ARGV.include?("--fetch")
  fetch!
else
  plan
  puts "(pass --fetch to download)"
end
