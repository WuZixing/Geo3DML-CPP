#!/usr/bin/env bash
set -e

echo "Push to origin/master..."
git push origin master
echo ""

echo "Push to github/master..."
git push github master
echo ""

echo "Current status..."
git status