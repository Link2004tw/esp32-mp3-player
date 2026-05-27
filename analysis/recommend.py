#!/usr/bin/env python3
"""Analyze playlog.json and recommend tracks from a local music folder."""

from __future__ import annotations

import argparse
import json
import os
import sys
from pathlib import Path

import numpy as np
import pandas as pd
from rich import print
from rich.table import Table
from sklearn.metrics.pairwise import cosine_similarity

try:
    import librosa
except ImportError:
    print("Install deps: pip install -r analysis/requirements.txt", file=sys.stderr)
    raise


def parse_log(path: Path) -> pd.DataFrame:
    with path.open(encoding="utf-8") as f:
        data = json.load(f)
    df = pd.DataFrame(data)
    if df.empty:
        return df
    df["listen_depth"] = df["duration_played"] / df["track_duration"].replace(0, np.nan)
    return df


def track_scores(df: pd.DataFrame) -> pd.DataFrame:
    if df.empty:
        return pd.DataFrame(columns=["track", "play_count", "avg_depth", "skip_rate", "score"])
    scores = (
        df.groupby("track")
        .agg(
            play_count=("track", "count"),
            avg_depth=("listen_depth", "mean"),
            skip_rate=("skipped", "mean"),
        )
        .reset_index()
    )
    scores["score"] = scores["play_count"] * scores["avg_depth"] * (1 - scores["skip_rate"])
    return scores.sort_values("score", ascending=False)


def playlist_stats(df: pd.DataFrame) -> pd.DataFrame:
    if df.empty or "playlist" not in df.columns:
        return pd.DataFrame()
    return (
        df.groupby("playlist")
        .agg(
            total_plays=("track", "count"),
            avg_depth=("listen_depth", "mean"),
            skip_rate=("skipped", "mean"),
        )
        .reset_index()
        .sort_values("avg_depth", ascending=False)
    )


def extract_features(path: Path) -> dict:
    y, sr = librosa.load(path, duration=60, mono=True)
    tempo, _ = librosa.beat.beat_track(y=y, sr=sr)
    return {
        "tempo": float(tempo) if np.ndim(tempo) == 0 else float(tempo[0]),
        "energy": float(np.mean(librosa.feature.rms(y=y))),
        "spectral_centroid": float(np.mean(librosa.feature.spectral_centroid(y=y, sr=sr))),
        "mfcc": librosa.feature.mfcc(y=y, sr=sr, n_mfcc=13).mean(axis=1).tolist(),
    }


def recommend(scores: pd.DataFrame, music_dir: Path, top_n: int = 5) -> list[tuple[str, float]]:
    if scores.empty:
        return []
    all_tracks = [f.name for f in music_dir.glob("*.mp3")]
    heard = set(scores["track"].tolist())
    unheard = [t for t in all_tracks if t not in heard]
    if not unheard:
        return []

    liked = scores[scores["score"] > scores["score"].median()]["track"].tolist()
    if not liked:
        liked = scores.head(3)["track"].tolist()

    liked_mfcc = []
    for t in liked:
        p = music_dir / t
        if p.exists():
            liked_mfcc.append(extract_features(p)["mfcc"])

    unheard_mfcc = []
    unheard_names = []
    for t in unheard:
        p = music_dir / t
        if p.exists():
            unheard_mfcc.append(extract_features(p)["mfcc"])
            unheard_names.append(t)

    if not liked_mfcc or not unheard_mfcc:
        return []

    sim = cosine_similarity(np.array(unheard_mfcc), np.array(liked_mfcc)).mean(axis=1)
    ranked = sorted(zip(unheard_names, sim), key=lambda x: -x[1])
    return ranked[:top_n]


def main() -> None:
    parser = argparse.ArgumentParser(description="ESP32 MP3 player log analysis")
    parser.add_argument("playlog", type=Path, help="playlog.json path")
    parser.add_argument("music_dir", type=Path, help="folder with .mp3 files")
    parser.add_argument("--top", type=int, default=5, help="recommendation count")
    args = parser.parse_args()

    df = parse_log(args.playlog)
    scores = track_scores(df)
    pl = playlist_stats(df)

    print("\n[bold]Playlist engagement[/bold]")
    if pl.empty:
        print("  (no data)")
    else:
        print(pl.to_string(index=False))

    print("\n[bold]Top tracks[/bold]")
    if scores.empty:
        print("  (no data)")
    else:
        print(scores.head(10).to_string(index=False))

    recs = recommend(scores, args.music_dir, args.top)
    print("\n[bold]Recommended (unheard)[/bold]")
    for track, sim in recs:
        print(f"  {track}  (similarity: {sim:.2f})")


if __name__ == "__main__":
    main()
