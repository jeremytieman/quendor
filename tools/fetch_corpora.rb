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
    sha256: nil
  },
  {
    name: "praxix.zip",
    url: "https://ifarchive.org/if-archive/infocom/interpreters/tools/praxix.zip",
    sha256: nil
  },
  {
    name: "strictz.z5",
    url: "https://ifarchive.org/if-archive/infocom/interpreters/tools/strictz.z5",
    sha256: nil
  }
].freeze

DENY_NAMES = %w[
  zork deadline suspect witness ballyhoo trinity bureaucracy amfv
  sherlock hitchhiker leather moonmist plundered seastalker
  spellbreaker starcross stationfall suspended
].freeze

def deny?(basename)
  stem = basename.sub(/\.(z[1-8]|dat)\z/i, "")
  return false if stem == basename
  DENY_NAMES.any? { |n| stem.downcase.start_with?(n) }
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
      puts "skip (exists): #{dest}"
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
