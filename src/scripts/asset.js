/** The address of a file in public/, wherever the site is served from. */
export const asset = (path) => `${import.meta.env.BASE_URL.replace(/\/$/, '')}${path}`;
