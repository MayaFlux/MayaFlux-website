"""HTML shared by the Hugo content converters."""


def youtube_embed(video_id: str) -> str:
    return (
        '<div class="tutorial-video"><iframe '
        'allow="accelerometer; autoplay; clipboard-write; encrypted-media; gyroscope; picture-in-picture; web-share; fullscreen" '
        'loading="eager" referrerpolicy="strict-origin-when-cross-origin" '
        f'src="https://www.youtube.com/embed/{video_id}?autoplay=0&amp;controls=1&amp;end=0&amp;loop=0&amp;mute=0&amp;start=0" '
        'title="YouTube video" allowfullscreen></iframe></div>'
    )
